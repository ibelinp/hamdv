//=========================================================================
// Name:            VoiceCodecStepTest.cpp
// Purpose:         Sends speech through the transmit and receive steps of
//                  every mode in src/vocoders.
//=========================================================================

#include <atomic>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "IVoiceCodec.h"
#include "VoiceCodecReceiveStep.h"
#include "VoiceCodecTransmitStep.h"
#include "VoiceMode.h"
#include "../../test/UnitTestCommon.h"

namespace {

constexpr int MODEM_RATE = IVoiceCodec::MODEM_SAMPLE_RATE;
constexpr int SPEECH_RATE = IVoiceCodec::SPEECH_SAMPLE_RATE;

std::atomic<float> g_offset(0.0f);

bool checkTrue(const char* description, bool condition)
{
    if (!condition) std::cout << "[" << description << "] ";
    return condition;
}

std::vector<short> loadSpeech()
{
    std::vector<short> speech;
    FILE* file = fopen(VOCODER_SOURCE_DIR "/nora_v2/test/testdata/speech.f32", "rb");
    if (file == nullptr) return speech;
    float sample = 0;
    while (fread(&sample, sizeof(sample), 1, file) == 1) speech.push_back((short)(sample * 32767));
    fclose(file);
    return speech;
}

// What the receive step reported.
struct Received
{
    std::vector<short> speech;
    std::vector<std::string> callsigns;
    int syncBlocks = 0;
    int numLocks = 0;
    bool inSync = false;
    float snr = 0;
    int largestOutput = 0;
};

void onStatus(void* state, IVoiceCodec::RxStatus const& status, const char* newCallsign) FREEDV_NONBLOCKING
{
    auto received = (Received*)state;
    if (status.sync)
    {
        received->syncBlocks++;
        received->snr = status.snrDb;
        if (!received->inSync) received->numLocks++;
    }
    received->inSync = status.sync;
    if (newCallsign != nullptr) received->callsigns.push_back(newCallsign);
}

// One mode, with a codec each for transmitting and receiving, as FreeDV has.
struct Station
{
    std::unique_ptr<IVoiceCodec> txCodec;
    std::unique_ptr<IVoiceCodec> rxCodec;
    GenericFIFO<VoiceCodecTransmitStep::StationId> ids{8};
    std::unique_ptr<VoiceCodecTransmitStep> tx;

    explicit Station(VoiceMode const& mode)
        : txCodec(VoiceModes::OpenCodec(mode))
        , rxCodec(VoiceModes::OpenCodec(mode))
    {
        if (txCodec) tx = std::make_unique<VoiceCodecTransmitStep>(*txCodec, ids);
    }

    // Returns false if the end of the over didn't come out in one piece.
    bool transmit(const char* callsign, std::vector<short> speech, std::vector<short>& onAir)
    {
        VoiceCodecTransmitStep::StationId id{};
        snprintf(id.callsign, sizeof(id.callsign), "%s", callsign);
        snprintf(id.grid, sizeof(id.grid), "EL95");
        ids.write(&id, 1);

        tx->reset();
        const int block = SPEECH_RATE / 50;
        for (size_t index = 0; index + block <= speech.size(); index += block)
        {
            int count = 0;
            short* out = tx->execute(&speech[index], block, &count);
            onAir.insert(onAir.end(), out, out + count);
        }

        tx->restartVocoder();
        int count = 0;
        short* out = tx->execute(speech.data(), 0, &count);
        onAir.insert(onAir.end(), out, out + count);
        bool endedWell = count > 0;
        tx->execute(speech.data(), 0, &count);
        return endedWell && count == 0;
    }

    Received receive(std::vector<short> onAir)
    {
        Received received;
        VoiceCodecReceiveStep rx(
            *rxCodec,
            +[]() FREEDV_NONBLOCKING { return g_offset.load(std::memory_order_relaxed); },
            &onStatus, &received);
        const int block = MODEM_RATE / 50;
        for (size_t index = 0; index + block <= onAir.size(); index += block)
        {
            int count = 0;
            short* out = rx.execute(&onAir[index], block, &count);
            received.largestOutput = std::max(received.largestOutput, count);
            received.speech.insert(received.speech.end(), out, out + count);
        }
        return received;
    }
};

void addSilence(std::vector<short>& onAir, double seconds)
{
    onAir.insert(onAir.end(), (size_t)(seconds * MODEM_RATE), 0);
}

// White noise some 15 dB below the signal (in the whole 4 kHz).
void addNoise(std::vector<short>& onAir)
{
    unsigned int seed = 1;
    for (auto& sample : onAir)
    {
        int noise = 0;
        for (int count = 0; count < 4; count++)
        {
            seed = seed * 1103515245u + 12345u;
            noise += (int)((seed >> 16) % 3600) - 1800;
        }
        sample = (short)std::clamp(sample + noise, -32768, 32767);
    }
}

// Moves the signal up by the given frequency.
std::vector<short> movedBy(std::vector<short> const& onAir, double hz)
{
    const int half = 127;
    std::vector<short> result(onAir.size(), 0);
    for (int n = half; n + half < (int)onAir.size(); n++)
    {
        double quadrature = 0;
        for (int k = -half; k <= half; k++)
        {
            if (k % 2 != 0) quadrature += onAir[n - k] * (2.0 / (M_PI * k)) * (0.54 + 0.46 * std::cos(M_PI * k / half));
        }
        double phase = 2 * M_PI * hz * n / MODEM_RATE;
        result[n] = (short)std::clamp(onAir[n] * std::cos(phase) - quadrature * std::sin(phase), -32768.0, 32767.0);
    }
    return result;
}

double rms(std::vector<short> const& samples)
{
    double sum = 0;
    for (auto sample : samples) sum += (double)sample * sample;
    return samples.empty() ? 0 : std::sqrt(sum / samples.size());
}

bool describesItself(VoiceMode const& mode)
{
    bool result = checkTrue("mode can't be found by its ID", VoiceModes::Find(mode.id) == &mode);
    result &= checkTrue("band makes no sense", mode.lowHz > 0 && mode.lowHz < mode.highHz && mode.highHz < 4000);
    // The end of an over is fetched as a whole, and at most a second fits.
    result &= checkTrue("end of over is too long",
        mode.maxTxEndSamples + VoiceCodecTransmitStep::SILENCE_SAMPLES <= MODEM_RATE);

    auto codec = VoiceModes::OpenCodec(mode);
    result &= checkTrue("codec doesn't open", codec != nullptr);
    if (codec) result &= checkTrue("end of over differs from the codec's", codec->txEndMaxOut() == mode.maxTxEndSamples);
    return result;
}

bool hearsTwoStations(VoiceMode const& mode, std::vector<short> const& speech)
{
    Station station(mode);
    std::vector<short> onAir;
    bool result = true;

    addSilence(onAir, 1);
    std::vector<short> over;
    result &= checkTrue("first over didn't end properly", station.transmit("N4IP", speech, over));
    double level = rms(over);
    onAir.insert(onAir.end(), over.begin(), over.end());
    addSilence(onAir, 3);
    result &= checkTrue("second over didn't end properly", station.transmit("W1AW", speech, onAir));
    addSilence(onAir, 3);
    addNoise(onAir);

    auto received = station.receive(onAir);
    std::cout << "[TX level " << level << ", SNR " << received.snr << " dB, locks " << received.numLocks
        << ", speech " << (double)received.speech.size() / SPEECH_RATE << " of " << 2.0 * speech.size() / SPEECH_RATE
        << " s at level " << rms(received.speech) << " (sent " << rms(speech) << ")] ";
    result &= checkTrue("callsigns weren't N4IP, W1AW",
        received.callsigns == std::vector<std::string>{ "N4IP", "W1AW" });
    result &= checkTrue("still in sync at the end", !received.inSync);
    result &= checkTrue("too little speech", received.speech.size() > 1.7 * speech.size());
    result &= checkTrue("too much speech", received.speech.size() < 2.2 * speech.size());
    result &= checkTrue("speech much louder or quieter",
        rms(received.speech) > rms(speech) / 2 && rms(received.speech) < rms(speech) * 2);
    // (What the sound card's FIFO is sure to have room for.)
    result &= checkTrue("too much speech at once", received.largestOutput <= mode.speechFrameSamples);
    result &= checkTrue("TX level is off", level > 5000 && level < 16384);
    return result;
}

bool followsClickTuning(VoiceMode const& mode, std::vector<short> const& speech)
{
    Station station(mode);
    std::vector<short> onAir;
    station.transmit("N4IP", speech, onAir);
    auto offTune = movedBy(onAir, 300);
    addSilence(offTune, 1);
    addNoise(offTune);

    // The signal's 300 Hz high: found once received audio's moved down by it.
    bool result = checkTrue("heard 300 Hz off tune", station.receive(offTune).callsigns.empty());
    g_offset.store(-300.0f);
    result &= checkTrue("not heard once tuned to",
        station.receive(offTune).callsigns == std::vector<std::string>{ "N4IP" });
    g_offset.store(0.0f);
    return result;
}

bool transmitsWithoutUnsendableCallsign(VoiceMode const& mode, std::vector<short> const& speech)
{
    Station station(mode);
    std::vector<short> onAir;
    bool result = checkTrue("over didn't end properly", station.transmit("PJ4/N4IP", speech, onAir));
    addSilence(onAir, 1);
    addNoise(onAir);
    auto received = station.receive(onAir);
    result &= checkTrue("not heard", received.syncBlocks > 0);
    result &= checkTrue("a callsign was heard", received.callsigns.empty());
    return result;
}

bool staysQuietOnNoise(VoiceMode const& mode)
{
    Station station(mode);
    std::vector<short> onAir;
    addSilence(onAir, 20);
    addNoise(onAir);
    auto received = station.receive(onAir);
    return checkTrue("found a signal in noise", received.syncBlocks == 0 && received.speech.empty());
}

bool missingWeightsAreNoticed(VoiceMode const& mode)
{
    VoiceModes::SetWeightsDir(VOCODER_SOURCE_DIR "/no_such_folder");
    bool result = checkTrue("available without weights", !VoiceModes::IsAvailable(mode));
    result &= checkTrue("opens without weights", VoiceModes::OpenCodec(mode) == nullptr);
    return result;
}

} // namespace

// Given a mode's ID, only tests that one.
int main(int argc, char** argv)
{
    auto speech = loadSpeech();
    if (speech.empty())
    {
        // Run somewhere other than where it was built (Windows builds are).
        std::cout << "SKIPPED: the source folder isn't here" << std::endl;
        return 0;
    }

    executeTestCase("radeIsTheDefault", []() {
        bool result = checkTrue("default isn't RADE V2", std::string(VoiceModes::Default().id) == "RADEV2");
        result &= checkTrue("RADE V2 isn't available", VoiceModes::IsAvailable(VoiceModes::Default()));
        result &= checkTrue("found a mode that doesn't exist", VoiceModes::Find("RADEV1") == nullptr);
        return result;
    });

    const std::pair<const char*, const char*> folders[] = { { "NORAV2", "nora_v2" }, { "MONDRIAN1", "mondrian" } };
    for (auto& [id, folder] : folders)
    {
        auto& mode = *VoiceModes::Find(id);
        std::string name = id;
        if (argc > 1 && name != argv[1]) continue;
        VoiceModes::SetWeightsDir(std::string(VOCODER_SOURCE_DIR "/") + folder + "/weights");
        executeTestCase(name + " describesItself", [&]() { return describesItself(mode); });
        executeTestCase(name + " hearsTwoStations", [&]() { return hearsTwoStations(mode, speech); });
        executeTestCase(name + " followsClickTuning", [&]() { return followsClickTuning(mode, speech); });
        executeTestCase(name + " transmitsWithoutUnsendableCallsign", [&]() { return transmitsWithoutUnsendableCallsign(mode, speech); });
        executeTestCase(name + " staysQuietOnNoise", [&]() { return staysQuietOnNoise(mode); });
        executeTestCase(name + " missingWeightsAreNoticed", [&]() { return missingWeightsAreNoticed(mode); });
    }

    return testResult();
}
