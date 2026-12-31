//=========================================================================
// Name:            VoiceCodecReceiveStep.cpp
// Purpose:         Receive pipeline step for the modes in src/vocoders.
//
// License:         BSD 2-clause, as the rest of FreeDV.
//=========================================================================

#include <algorithm>
#include <cmath>
#include <cstring>

#include "VoiceCodecReceiveStep.h"

namespace {

constexpr double TWO_PI = 6.283185307179586;

// Modem audio given to the codec at a time (120 ms).
constexpr int MODEM_BLOCK = 960;

// When a signal's found, a codec hands over everything it had buffered while
// looking, which can be seconds. Playing it all would leave the rest of the
// over that late, so of anything longer than CATCH_UP only the last KEEP is
// played.
constexpr int CATCH_UP_SAMPLES = IVoiceReceiver::SPEECH_SAMPLE_RATE / 2;
constexpr int KEEP_SAMPLES = 300 * IVoiceReceiver::SPEECH_SAMPLE_RATE / 1000;

// The least speech that can be handed out at a time (30 ms). FreeDV gives 20
// ms of radio audio at a time, so this is handed out faster than it's played.
constexpr int MIN_OUTPUT_SAMPLES = 480;

} // namespace

VoiceCodecReceiveStep::VoiceCodecReceiveStep(
    IVoiceReceiver& receiver, realtime_fp<float()> const& freqOffsetFn, StatusFn const& statusFn, void* state)
    : receiver_(receiver)
    , freqOffsetFn_(freqOffsetFn)
    , statusFn_(statusFn)
    , state_(state)
    , modem_(std::make_unique<float[]>(MODEM_BLOCK))
    , speech_(std::make_unique<float[]>(receiver.rxMaxOut(MODEM_BLOCK)))
    , speechShort_(std::make_unique<short[]>(receiver.rxMaxOut(MODEM_BLOCK)))
    , outputSamples_(std::make_unique<short[]>(IVoiceReceiver::SPEECH_SAMPLE_RATE))
    , outputFifo_(4 * IVoiceReceiver::SPEECH_SAMPLE_RATE)
{
    // Hilbert transformer with a Hamming window.
    for (int index = 0; index < HILBERT_LENGTH; index++)
    {
        int n = index - HILBERT_HALF_LENGTH;
        double window = 0.54 + 0.46 * std::cos(TWO_PI * n / (HILBERT_LENGTH - 1));
        hilbertTaps_[index] = (n % 2 == 0) ? 0.0f : (float)(window * 4.0 / (TWO_PI * n));
    }

    reset();
}

int VoiceCodecReceiveStep::getInputSampleRate() const FREEDV_NONBLOCKING
{
    return IVoiceReceiver::MODEM_SAMPLE_RATE;
}

int VoiceCodecReceiveStep::getOutputSampleRate() const FREEDV_NONBLOCKING
{
    return IVoiceReceiver::SPEECH_SAMPLE_RATE;
}

short* VoiceCodecReceiveStep::execute(short* inputSamples, int numInputSamples, int* numOutputSamples) FREEDV_NONBLOCKING
{
    int maxOutput = std::clamp(3 * numInputSamples, MIN_OUTPUT_SAMPLES, (int)IVoiceReceiver::SPEECH_SAMPLE_RATE);

    while (numInputSamples > 0)
    {
        int block = std::min(numInputSamples, MODEM_BLOCK);
        ConvertToFloatSampleType_<float, short>(inputSamples, modem_.get(), block);
        inputSamples += block;
        numInputSamples -= block;

        shiftFrequency_(modem_.get(), block, freqOffsetFn_());

        // (NORA V2 sorts a list when it looks for a signal, for which glibc's
        // qsort() may take some memory.)
        FREEDV_BEGIN_REALTIME_UNSAFE
        queueSpeech_(receiver_.rx(modem_.get(), block, speech_.get()));
        FREEDV_END_REALTIME_UNSAFE

        auto status = receiver_.rxStatus();
        bool isNewCallsign = strcmp(status.callsign, lastCallsign_) != 0;
        if (isNewCallsign)
        {
            memcpy(lastCallsign_, status.callsign, sizeof(lastCallsign_));
        }
        statusFn_(state_, status, isNewCallsign && status.callsign[0] != 0 ? lastCallsign_ : nullptr);
    }

    *numOutputSamples = std::min(outputFifo_.numUsed(), maxOutput);
    if (*numOutputSamples > 0)
    {
        outputFifo_.read(outputSamples_.get(), *numOutputSamples);
    }
    return outputSamples_.get();
}

void VoiceCodecReceiveStep::reset() FREEDV_NONBLOCKING
{
    receiver_.resetRx();
    outputFifo_.reset();
    memset(history_, 0, sizeof(history_));
    memset(lastCallsign_, 0, sizeof(lastCallsign_));
    historyIdx_ = 0;
    phase_ = 0.0;
}

void VoiceCodecReceiveStep::shiftFrequency_(float* samples, int numSamples, float offsetHz) FREEDV_NONBLOCKING
{
    for (int index = 0; index < numSamples; index++)
    {
        history_[historyIdx_] = history_[historyIdx_ + HILBERT_LENGTH] = samples[index];
        historyIdx_ = (historyIdx_ + 1) % HILBERT_LENGTH;

        // Oldest first. Delayed the same whether shifted or not, so changing
        // the offset leaves no gap in the signal.
        const float* recent = &history_[historyIdx_];
        float inPhase = recent[HILBERT_HALF_LENGTH];
        if (offsetHz == 0.0f)
        {
            samples[index] = inPhase;
            continue;
        }

        float quadrature = 0.0f;
        for (int tap = 0; tap < HILBERT_LENGTH; tap++)
        {
            quadrature += hilbertTaps_[tap] * recent[HILBERT_LENGTH - 1 - tap];
        }

        phase_ += TWO_PI * offsetHz / IVoiceReceiver::MODEM_SAMPLE_RATE;
        phase_ = std::fmod(phase_, TWO_PI);
        samples[index] = inPhase * (float)std::cos(phase_) - quadrature * (float)std::sin(phase_);
    }
}

void VoiceCodecReceiveStep::queueSpeech_(int numSpeech) FREEDV_NONBLOCKING
{
    if (numSpeech <= 0) return;

    float* speech = speech_.get();
    if (numSpeech > CATCH_UP_SAMPLES)
    {
        speech += numSpeech - KEEP_SAMPLES;
        numSpeech = KEEP_SAMPLES;
    }

    ConvertToIntSampleType_<short, float>(speech, speechShort_.get(), numSpeech);

    // (There's always room: speech is fetched faster than it comes.)
    outputFifo_.write(speechShort_.get(), numSpeech);
}
