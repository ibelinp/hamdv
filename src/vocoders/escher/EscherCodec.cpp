//=========================================================================
// Name:            EscherCodec.cpp
// Purpose:         Escher (escher.c) as an IVoiceCodec, through an FM radio.
//
// License:         BSD 2-clause, as the rest of FreeDV.
//=========================================================================

#include <algorithm>
#include <cmath>
#include <cstring>

#include "../IVoiceCodec.h"
#include "../VoiceCodecs.h"
#include "escher.h"

namespace {

constexpr int RATIO = ESCHER_SIGNAL_RATE / IVoiceCodec::MODEM_SAMPLE_RATE;
constexpr double PI = 3.14159265358979323846;
static_assert(RATIO * IVoiceCodec::MODEM_SAMPLE_RATE == ESCHER_SIGNAL_RATE);
static_assert(ESCHER_SPEECH_RATE == IVoiceCodec::SPEECH_SAMPLE_RATE);

// The deviation (Hz) that's sent at full scale. Its peaks are at about 3500.
constexpr float FULL_SCALE_DEVIATION_HZ = 3600;

// An SNR in 3 kHz from one in 1 Hz.
constexpr float BANDWIDTH_DB = 34.77f;

// Low pass between 8 and 24 kHz, at the latter. Escher's signal ends at about
// 2.5 kHz, and it listens to the noise up to 2.85.
class RateFilter
{
public:
    static constexpr int TAPS = 96 + 1;

    RateFilter()
    {
        constexpr double CUTOFF_HZ = 3600;
        for (int index = 0; index < TAPS; index++)
        {
            double n = index - TAPS / 2;
            double ideal = n == 0 ? 2 * CUTOFF_HZ / ESCHER_SIGNAL_RATE : std::sin(2 * PI * CUTOFF_HZ / ESCHER_SIGNAL_RATE * n) / (PI * n);
            taps_[index] = (float)(ideal * (0.54 + 0.46 * std::cos(2 * PI * n / (TAPS - 1))));
        }
        reset();
    }

    void reset()
    {
        std::fill(std::begin(history_), std::end(history_), 0.0f);
        index_ = 0;
    }

    void push(float sample)
    {
        history_[index_] = history_[index_ + TAPS] = sample;
        index_ = (index_ + 1) % TAPS;
    }

    float output() const
    {
        float sum = 0;
        for (int tap = 0; tap < TAPS; tap++) sum += taps_[tap] * history_[index_ + tap]; // (symmetrical)
        return sum;
    }

private:
    float taps_[TAPS];
    float history_[2 * TAPS];
    int index_;
};

// Escher takes an FM radio's loudspeaker audio, which has been through the
// radio's de-emphasis. That of a data output usually hasn't, and is given the
// same here. Which of the two it is, is told by how much weaker the upper part
// of Escher's band is than the lower, of noise and signal alike: some 6 to 8
// dB from a loudspeaker, 1 to 3 dB from a data output.
class Deemphasis
{
public:
    Deemphasis() { reset(); }

    void reset()
    {
        low_ = high_ = {};
        lowPower_ = highPower_ = 0;
        numSamples_ = 0;
        output_ = 0;
    }

    // Returns true if the kind of audio turns out to be another than thought.
    bool process(float* samples, int numSamples)
    {
        for (int index = 0; index < numSamples; index++)
        {
            float low = low_.process(samples[index], LOW);
            float high = high_.process(samples[index], HIGH);
            lowPower_ += low * low;
            highPower_ += high * high;
            output_ = POLE * output_ + samples[index];
            if (isFlat_) samples[index] = output_ * GAIN;
        }

        numSamples_ += numSamples;
        if (numSamples_ < IVoiceCodec::MODEM_SAMPLE_RATE / 2) return false;

        constexpr float SILENCE = 1e-7f; // next to nothing
        constexpr float FLAT_RATIO = 0.40f;    // -4.0 dB
        constexpr float SPEAKER_RATIO = 0.30f; // -5.2 dB
        constexpr float KEPT = 0.75f;          // of what came before: some 2 s count
        bool wasFlat = isFlat_;
        if (lowPower_ + highPower_ > SILENCE)
        {
            if (highPower_ > FLAT_RATIO * lowPower_) isFlat_ = true;
            if (highPower_ < SPEAKER_RATIO * lowPower_) isFlat_ = false;
        }
        numSamples_ = 0;
        lowPower_ *= KEPT;
        highPower_ *= KEPT;
        return wasFlat != isFlat_;
    }

private:
    struct Band { float b, a1, a2; };

    struct Filter
    {
        float x1 = 0, x2 = 0, y1 = 0, y2 = 0;

        float process(float x, Band const& band)
        {
            float y = band.b * (x - x2) - band.a1 * y1 - band.a2 * y2;
            x2 = x1; x1 = x;
            y2 = y1; y1 = y;
            return y;
        }
    };

    static Band bandPass(double centreHz, double widthHz)
    {
        double w = 2 * PI * centreHz / IVoiceCodec::MODEM_SAMPLE_RATE;
        double alpha = std::sin(w) * widthHz / (2 * centreHz);
        // (The same noise power through each, whatever its width.)
        return { (float)(alpha / (1 + alpha) / std::sqrt(widthHz)), (float)(-2 * std::cos(w) / (1 + alpha)), (float)((1 - alpha) / (1 + alpha)) };
    }

    const Band LOW = bandPass(700, 400);
    const Band HIGH = bandPass(1700, 600);
    const float POLE = (float)std::exp(-2 * PI * 200 / IVoiceCodec::MODEM_SAMPLE_RATE);
    static constexpr float GAIN = 0.5f;

    Filter low_;
    Filter high_;
    float lowPower_;
    float highPower_;
    int numSamples_;
    float output_;
    bool isFlat_ = false; // stays as it was from one over to the next
};

class EscherCodec final : public IVoiceCodec
{
public:
    explicit EscherCodec(escher_t* handle) : handle_(handle)
    {
        resetTx();
        resetRx();
    }

    ~EscherCodec() override { escher_close(handle_); }

    EscherCodec(EscherCodec const&) = delete;
    EscherCodec& operator=(EscherCodec const&) = delete;

    // The library only allocates memory and reads files in its open call.
    FREEDV_BEGIN_VERIFIED_SAFE

    bool setTxId(const char* callsign, const char* grid) FREEDV_NONBLOCKING override
    {
        return escher_tx_set_id(handle_, callsign, grid) == 0;
    }

    void resetTx() FREEDV_NONBLOCKING override
    {
        escher_tx_reset(handle_);
        txFilter_.reset();
    }

    int txMaxOut(int numSpeech) const FREEDV_NONBLOCKING override { return (3 * numSpeech / 2 + ESCHER_SIGNAL_FRAME) / RATIO; }

    int tx(const float* speech, int numSpeech, float* modemOut) FREEDV_NONBLOCKING override
    {
        int numOut = 0;
        while (numSpeech > 0)
        {
            int count = std::min(numSpeech, (int)ESCHER_SPEECH_FRAME);
            numOut += toModem_(escher_tx(handle_, speech, count, signal_), &modemOut[numOut]);
            speech += count;
            numSpeech -= count;
        }
        return numOut;
    }

    int txEndMaxOut() const FREEDV_NONBLOCKING override { return ESCHER_TX_END_MAX / RATIO; }
    int txEnd(float* modemOut) FREEDV_NONBLOCKING override { return toModem_(escher_tx_end(handle_, signal_), modemOut); }

    void resetRx() FREEDV_NONBLOCKING override
    {
        escher_rx_reset(handle_);
        rxFilter_.reset();
        deemphasis_.reset();
        unsyncedSamples_ = 0;
    }

    int rxMaxOut(int numModem) const FREEDV_NONBLOCKING override
    {
        // (Each block given to it may bring what it had kept.)
        int blocks = numModem / RX_BLOCK + 1;
        return blocks * ESCHER_RX_MAX_OUT(RATIO * RX_BLOCK);
    }

    int rx(const float* modem, int numModem, float* speechOut) FREEDV_NONBLOCKING override
    {
        int numOut = 0;
        while (numModem > 0)
        {
            int count = std::min(numModem, RX_BLOCK);
            std::copy(modem, modem + count, audio_);
            modem += count;
            numModem -= count;

            if (deemphasis_.process(audio_, count)) escher_rx_reset(handle_);
            for (int index = 0; index < count; index++)
            {
                for (int phase = 0; phase < RATIO; phase++)
                {
                    rxFilter_.push(phase == 0 ? audio_[index] * RATIO : 0.0f);
                    signal_[RATIO * index + phase] = rxFilter_.output();
                }
            }
            numOut += escher_rx_audio(handle_, signal_, RATIO * count, &speechOut[numOut]);

            // Left alone, it would name the previous station at the start of
            // the next one's over.
            escher_status_t status;
            escher_rx_status(handle_, &status);
            unsyncedSamples_ = status.sync ? 0 : unsyncedSamples_ + count;
            if (unsyncedSamples_ >= MODEM_SAMPLE_RATE && status.callsign[0] != 0)
            {
                escher_rx_reset(handle_);
                unsyncedSamples_ = 0;
            }
        }
        return numOut;
    }

    RxStatus rxStatus() const FREEDV_NONBLOCKING override
    {
        escher_status_t status;
        escher_rx_status(handle_, &status);

        RxStatus result{};
        result.sync = status.sync != 0;
        result.snrDb = result.sync ? status.cn0_db - BANDWIDTH_DB : 0.0f;
        // (No tuning error: an FM radio's audio doesn't show it.)
        static_assert(sizeof(status.callsign) == sizeof(result.callsign));
        memcpy(result.callsign, status.callsign, sizeof(result.callsign));
        result.callsign[sizeof(result.callsign) - 1] = 0;
        return result;
    }

    FREEDV_END_VERIFIED_SAFE

private:
    static constexpr int RX_BLOCK = 960; // 120 ms, what it's given at a time

    // numSignal is always whole frames, so there's no remainder.
    int toModem_(int numSignal, float* modemOut) FREEDV_NONBLOCKING
    {
        for (int index = 0; index < numSignal; index++)
        {
            txFilter_.push(signal_[index] / FULL_SCALE_DEVIATION_HZ);
            if (index % RATIO == 0) modemOut[index / RATIO] = txFilter_.output();
        }
        return numSignal / RATIO;
    }

    escher_t* handle_;
    RateFilter txFilter_;
    RateFilter rxFilter_;
    Deemphasis deemphasis_;
    float audio_[RX_BLOCK];
    float signal_[std::max<int>(ESCHER_TX_END_MAX, RATIO * RX_BLOCK)];
    int unsyncedSamples_ = 0;
};

} // namespace

std::unique_ptr<IVoiceCodec> OpenEscherCodec(std::string const& weightsPath)
{
    auto handle = escher_open(weightsPath.c_str());
    if (handle == nullptr) return nullptr;
    return std::make_unique<EscherCodec>(handle);
}
