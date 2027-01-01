//=========================================================================
// Name:            VoiceCodecStepTest.cpp
// Purpose:         Sends speech through the transmit and receive steps of
//                  every mode in src/vocoders.
//=========================================================================

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "IRadeReceiver.h"
#include "IVoiceCodec.h"
#include "ModeDetector.h"
#include "VoiceCodecReceiveStep.h"
#include "VoiceCodecTransmitStep.h"
#include "VoiceMode.h"
#include "../../test/UnitTestCommon.h"

extern "C"
{
#include "rade_v2_n4ip/names.h"
#include "rx2.h"
}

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

std::vector<std::string> roomForCallsigns()
{
    std::vector<std::string> callsigns;
    callsigns.reserve(1000);
    return callsigns;
}

// What the receive step reported.
struct Received
{
    std::vector<short> speech;
    std::vector<std::string> callsigns = roomForCallsigns(); // (nothing's allocated while receiving)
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

    // Returns false if the end of the over didn't come out complete.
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

        // A long end comes in pieces, without anything missing in between.
        tx->restartVocoder();
        int expected = tx->numWaiting();
        int numEnd = 0;
        bool endedWell = expected > VoiceCodecTransmitStep::SILENCE_SAMPLES;
        while (tx->numWaiting() > 0)
        {
            int count = 0;
            short* out = tx->execute(speech.data(), 0, &count);
            onAir.insert(onAir.end(), out, out + count);
            numEnd += count;
            endedWell &= count == VoiceCodecTransmitStep::MAX_OUTPUT_SAMPLES || tx->numWaiting() == 0;
            if (count == 0 || count > VoiceCodecTransmitStep::MAX_OUTPUT_SAMPLES) return false;
        }
        int count = 0;
        tx->execute(speech.data(), 0, &count);
        return endedWell && numEnd == expected && count == 0;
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

// How fast a signal fades is measured.
bool isFadingMeasured(VoiceMode const& mode, std::vector<short> const& speech)
{
    constexpr double PI = 3.14159265358979;
    constexpr double FADES_HZ = 0.5; // in and out of phase, so 1 Hz wide

    Station station(mode);
    std::vector<short> steady;
    if (!checkTrue("weights can't be used", station.txCodec != nullptr)) return false;
    // (In one over: between two, the signal's phase jumps.)
    std::vector<short> longSpeech;
    for (int count = 0; count < 4; count++) longSpeech.insert(longSpeech.end(), speech.begin(), speech.end());
    station.transmit("N4IP", longSpeech, steady);
    std::vector<short> fading(steady);
    for (size_t index = 0; index < fading.size(); index++)
    {
        fading[index] = (short)(fading[index] * std::cos(2 * PI * FADES_HZ * index / MODEM_RATE));
    }

    auto measure = [](std::vector<short> const& onAir) {
        ModeDetector detector;
        detector.setEnabled(true);
        detector.push(onAir.data(), (int)onAir.size());
        return detector.heard();
    };
    auto ofSteady = measure(steady);
    auto ofFading = measure(fading);
    printf("%.0f s, fading %.2f and %.2f Hz, at most %.2f and %.2f Hz...",
        (double)steady.size() / MODEM_RATE, ofSteady.fadingHz, ofFading.fadingHz, ofSteady.fastestFadingHz, ofFading.fastestFadingHz);
    bool result = checkTrue("steady signal fades", ofSteady.fadingHz > 0 && ofSteady.fadingHz < 0.3f);
    result &= checkTrue("fading is wrong", ofFading.fadingHz > 0.5f && ofFading.fadingHz < 2.0f);
    result &= checkTrue("fastest is wrong", ofFading.fastestFadingHz >= ofFading.fadingHz * 0.8f);
    return result;
}

// The mode's told by its signal alone, for as long as it's there and a while
// after.
bool isDetected(VoiceMode const& mode, std::vector<short> const& speech)
{
    Station station(mode);
    std::vector<short> onAir;
    if (!checkTrue("weights can't be used", station.txCodec != nullptr)) return false;
    addSilence(onAir, 1);
    station.transmit("N4IP", speech, onAir);
    size_t end = onAir.size();
    addSilence(onAir, ModeDetector::REMEMBER_SECONDS + 10);

    ModeDetector detector;
    detector.setEnabled(true);
    const int block = MODEM_RATE / 10;
    bool result = true;
    bool wasHeard = false;
    bool wasRemembered = false;
    for (size_t index = 0; index + block <= onAir.size(); index += block)
    {
        detector.push(&onAir[index], block);
        auto heard = detector.heard();
        if (heard.modeId == nullptr) continue;
        if (!checkTrue(heard.modeId, std::string(heard.modeId) == mode.id)) return false;
        if (heard.hasMeasurements && index > MODEM_RATE * 4 && index < end)
        {
            wasHeard = true;
            result &= checkTrue("offset is wrong", std::abs(heard.offsetHz) < 5);
        }
        wasRemembered |= !heard.isNow && heard.secondsAgo > ModeDetector::REMEMBER_SECONDS / 2;
    }
    result &= checkTrue("not heard", wasHeard);
    result &= checkTrue("not remembered", wasRemembered);
    result &= checkTrue("not forgotten", detector.heard().modeId == nullptr);

    detector.push(onAir.data(), (int)end);
    result &= checkTrue("not heard again", detector.heard().modeId != nullptr);
    detector.reset();
    result &= checkTrue("still there after a reset", detector.heard().modeId == nullptr);
    return result;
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
    result &= checkTrue("too much speech", received.speech.size() < (mode.isFm ? 2.4 : 2.2) * speech.size()); // (Escher goes on for a second)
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

// What was sent, as it comes out of an FM radio's data output, and out of its
// loudspeaker (after de-emphasis), either way up.
bool hearsAnyFmRadio(VoiceMode const& mode, std::vector<short> const& speech)
{
    Station station(mode);
    std::vector<short> onAir;
    addSilence(onAir, 1);
    station.transmit("N4IP", speech, onAir);
    addSilence(onAir, 1);
    addNoise(onAir);

    bool result = true;
    for (bool isSpeaker : { false, true, false })
    {
        for (int sign : { 1, -1 })
        {
            const double pole = std::exp(-2 * M_PI * 200 / MODEM_RATE);
            double state = 0;
            std::vector<short> audio;
            for (auto sample : onAir)
            {
                state = pole * state + sample;
                audio.push_back((short)std::clamp(sign * (isSpeaker ? 0.2 * state : 0.5 * sample), -32768.0, 32767.0));
            }
            auto received = station.receive(audio);
            std::cout << "[" << (isSpeaker ? "speaker" : "data") << " SNR " << received.snr << " dB] ";
            result &= checkTrue("callsign", received.callsigns == std::vector<std::string>{ "N4IP" });
            result &= checkTrue("too little speech", received.speech.size() > 0.8 * speech.size());
        }
    }
    return result;
}

bool transmitsWithoutUnsendableCallsign(VoiceMode const& mode, std::vector<short> const& speech)
{
    Station station(mode);
    std::vector<short> onAir;
    bool result = checkTrue("over didn't end properly", station.transmit("N4IP/MARITIME", speech, onAir));
    addSilence(onAir, 1);
    addNoise(onAir);
    auto received = station.receive(onAir);
    result &= checkTrue("not heard", received.syncBlocks > 0);
    result &= checkTrue("a callsign was heard", received.callsigns.empty());
    return result;
}

// A steady carrier on top of the signal, and stronger: someone tuning up, or
// a broadcast station.
bool hearsThroughCarrier(VoiceMode const& mode, std::vector<short> const& speech)
{
    Station station(mode);
    std::vector<short> onAir;
    addSilence(onAir, 1);
    std::vector<short> over;
    station.transmit("N4IP", speech, over);
    for (auto& sample : over) sample = (short)(sample / 4);
    double level = rms(over) * std::sqrt(2.0) * 2; // 6 dB above it
    onAir.insert(onAir.end(), over.begin(), over.end());
    addSilence(onAir, 2);
    for (size_t index = 0; index < onAir.size(); index++)
    {
        onAir[index] = (short)std::clamp(onAir[index] + level * std::sin(2 * M_PI * 1234.5 * index / MODEM_RATE), -32768.0, 32767.0);
    }
    auto received = station.receive(onAir);
    std::cout << "[SNR " << received.snr << " dB, speech " << (double)received.speech.size() / SPEECH_RATE << " of "
        << (double)speech.size() / SPEECH_RATE << " s at level " << rms(received.speech) << "] ";
    bool result = checkTrue("callsign wasn't N4IP", received.callsigns == std::vector<std::string>{ "N4IP" });
    result &= checkTrue("too little speech", received.speech.size() > 0.85 * speech.size());
    result &= checkTrue("the carrier spoils the signal", received.snr > 10);
    return result;
}

// A few ms of audio lost by a sound card, halfway. What's left is some 5 s, and
// the SNR shown takes 2 s to follow: it's negative if that's how long it took
// to hear the signal again.
bool hearsAfterLostAudio(VoiceMode const& mode, std::vector<short> const& speech)
{
    Station station(mode);
    std::vector<short> onAir;
    addSilence(onAir, 1);
    station.transmit("N4IP", speech, onAir);
    addSilence(onAir, 1);
    auto half = onAir.begin() + (long)onAir.size() / 2;
    onAir.erase(half, half + MODEM_RATE * 8 / 1000);
    addNoise(onAir);
    auto received = station.receive(onAir);
    std::cout << "[SNR " << received.snr << " dB, speech " << (double)received.speech.size() / SPEECH_RATE << " of "
        << (double)speech.size() / SPEECH_RATE << " s] ";
    bool result = checkTrue("too little speech", received.speech.size() > 0.85 * speech.size());
    result &= checkTrue("took too long to recover", received.snr > 4);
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

// The samples of a 16 bit mono WAV file with the usual 44 byte header.
std::vector<short> loadWav(const char* path)
{
    std::vector<short> samples;
    FILE* file = fopen(path, "rb");
    if (file == nullptr) return samples;
    fseek(file, 44, SEEK_SET);
    unsigned char bytes[2];
    while (fread(bytes, 1, sizeof(bytes), file) == sizeof(bytes)) samples.push_back((short)(bytes[0] | bytes[1] << 8));
    fclose(file);
    return samples;
}

// The recording that comes with the receiver has to sound as its author's
// does, and the same through FreeDV's wrapper, however the audio's cut up.
bool radeReceiverMatchesReference(VoiceMode const& mode)
{
    auto onAir = loadWav(VOCODER_SOURCE_DIR "/rade_v2_n4ip/test/received.wav");
    auto expected = loadWav(VOCODER_SOURCE_DIR "/rade_v2_n4ip/test/expected.wav");
    auto receiver = VoiceModes::OpenRadeReceiver(mode);
    if (!checkTrue("no recordings or weights", !onAir.empty() && !expected.empty() && receiver != nullptr)) return false;

    std::vector<float> modem;
    modem.reserve(onAir.size() + 1000 + RX2_IN_MAX);
    for (auto sample : onAir) modem.push_back(sample / 32768.0f);
    modem.resize(modem.size() + 1000 + RX2_IN_MAX, 0.0f);

    // As the receiver's own program does it: speech goes where it was sent,
    // with silence where there's no signal.
    std::unique_ptr<rx2, decltype(&rx2_close)> library(
        rx2_open(VOCODER_SOURCE_DIR "/rade_v2_n4ip/weights/rade2_n4ip.bin"), &rx2_close);
    std::vector<float> placed;
    std::vector<float> speech;
    size_t position = 0;
    while (position < onAir.size() + 1000)
    {
        float out[RX2_OUT_MAX];
        int needed = rx2_nin(library.get());
        int numOut = rx2_process(library.get(), &modem[position], out);
        position += needed;
        if (numOut == 0) continue;
        size_t start = 2 * (size_t)rx2_start(library.get());
        if (start > placed.size() + 1280) placed.resize(start, 0.0f);
        placed.insert(placed.end(), out, out + numOut);
        speech.insert(speech.end(), out, out + numOut);
    }

    double difference = 0;
    double power = 0;
    for (size_t index = 0; index < std::min(placed.size(), expected.size()); index++)
    {
        difference += std::pow(placed[index] * 32767.0 - expected[index], 2);
        power += (double)expected[index] * expected[index];
    }
    double differenceDb = 10 * std::log10(difference / power + 1e-12);
    std::cout << "[difference " << differenceDb << " dB] ";
    bool result = checkTrue("speech has another length", placed.size() == expected.size());
    result &= checkTrue("doesn't sound as it should", differenceDb < -30);

    std::vector<float> wrapped;
    const int blocks[] = { 160, 1, 333, 960, 77 };
    size_t start = 0;
    for (int count = 0; start < position; count++)
    {
        int block = (int)std::min<size_t>(blocks[count % 5], position - start);
        std::vector<float> out(receiver->rxMaxOut(block));
        int numOut = receiver->rx(&modem[start], block, out.data());
        start += block;
        if (!checkTrue("more speech than announced", numOut <= (int)out.size())) return false;
        wrapped.insert(wrapped.end(), out.begin(), out.begin() + numOut);
    }
    result &= checkTrue("sounds different in FreeDV", wrapped == speech);
    return result;
}

bool radeReceiverStaysQuietOnNoise(VoiceMode const& mode)
{
    auto receiver = VoiceModes::OpenRadeReceiver(mode);
    if (!checkTrue("doesn't open", receiver != nullptr)) return false;

    std::vector<short> onAir;
    addSilence(onAir, 20);
    addNoise(onAir);

    Received received;
    VoiceCodecReceiveStep rx(*receiver, +[]() FREEDV_NONBLOCKING { return 0.0f; }, &onStatus, &received);
    size_t numSpeech = 0;
    for (size_t index = 0; index + 160 <= onAir.size(); index += 160)
    {
        int count = 0;
        rx.execute(&onAir[index], 160, &count);
        numSpeech += count;
    }
    return checkTrue("found a signal in noise", received.syncBlocks == 0 && numSpeech == 0);
}

bool radeReceiverDescribesItself(VoiceMode const& mode)
{
    // Everyone else receives it as plain RADE V2, so that's what it's
    // reported as, and where.
    bool result = checkTrue("isn't RADE", mode.isRade() && VoiceModes::OpenCodec(mode) == nullptr);
    result &= checkTrue("isn't reported as RADE V2", std::string(mode.reportId()) == VoiceModes::Default().reportId());
    result &= checkTrue("is shown on another site", mode.site == VoiceModes::Default().site);
    result &= checkTrue("can't be told from RADE V2 when saved", VoiceModes::Find(mode.id) == &mode);
    result &= checkTrue("RADE V2 has another receiver", VoiceModes::OpenRadeReceiver(VoiceModes::Default()) == nullptr);
    return result;
}

bool missingWeightsAreNoticed(VoiceMode const& mode)
{
    VoiceModes::SetWeightsDir(VOCODER_SOURCE_DIR "/no_such_folder");
    bool result = checkTrue("available without weights", !VoiceModes::IsAvailable(mode));
    result &= checkTrue("opens without weights",
        VoiceModes::OpenCodec(mode) == nullptr && VoiceModes::OpenRadeReceiver(mode) == nullptr);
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
        std::string order;
        for (auto& mode : VoiceModes::All()) order += std::string(mode.id) + " ";
        result &= checkTrue("modes are in another order", order == "NORAV2 NORAV1 PACEV1 MONDRIAN1 RADEV2N4IP RADEV2 ESCHER1 ");
        result &= checkTrue("found a mode that doesn't exist", VoiceModes::Find("RADEV1") == nullptr);
        return result;
    });

    const std::pair<const char*, const char*> folders[] = { { "NORAV2", "nora_v2" }, { "NORAV1", "nora_v1" }, { "PACEV1", "pace" }, { "MONDRIAN1", "mondrian" }, { "ESCHER1", "escher" } };
    for (auto& [id, folder] : folders)
    {
        auto& mode = *VoiceModes::Find(id);
        std::string name = id;
        if (argc > 1 && name != argv[1]) continue;
        VoiceModes::SetWeightsDir(std::string(VOCODER_SOURCE_DIR "/") + folder + "/weights");
        executeTestCase(name + " describesItself", [&]() { return describesItself(mode); });
        executeTestCase(name + " hearsTwoStations", [&]() { return hearsTwoStations(mode, speech); });
        if (mode.isFm)
        {
            executeTestCase(name + " hearsAnyFmRadio", [&]() { return hearsAnyFmRadio(mode, speech); });
        }
        else
        {
            executeTestCase(name + " followsClickTuning", [&]() { return followsClickTuning(mode, speech); });
            executeTestCase(name + " isDetected", [&]() { return isDetected(mode, speech); });
            executeTestCase(name + " isFadingMeasured", [&]() { return isFadingMeasured(mode, speech); });
        }
        if (name == "MONDRIAN1") executeTestCase(name + " hearsThroughCarrier", [&]() { return hearsThroughCarrier(mode, speech); });
        if (name == "PACEV1") executeTestCase(name + " hearsAfterLostAudio", [&]() { return hearsAfterLostAudio(mode, speech); });
        executeTestCase(name + " transmitsWithoutUnsendableCallsign", [&]() { return transmitsWithoutUnsendableCallsign(mode, speech); });
        executeTestCase(name + " staysQuietOnNoise", [&]() { return staysQuietOnNoise(mode); });
        executeTestCase(name + " missingWeightsAreNoticed", [&]() { return missingWeightsAreNoticed(mode); });
    }

    auto& n4ip = *VoiceModes::Find("RADEV2N4IP");
    if (argc <= 1 || std::string(argv[1]) == n4ip.id)
    {
        VoiceModes::SetWeightsDir(VOCODER_SOURCE_DIR "/rade_v2_n4ip/weights");
        executeTestCase("RADEV2N4IP describesItself", [&]() { return radeReceiverDescribesItself(n4ip); });
        executeTestCase("RADEV2N4IP matchesReference", [&]() { return radeReceiverMatchesReference(n4ip); });
        executeTestCase("RADEV2N4IP staysQuietOnNoise", [&]() { return radeReceiverStaysQuietOnNoise(n4ip); });
        executeTestCase("RADEV2N4IP missingWeightsAreNoticed", [&]() { return missingWeightsAreNoticed(n4ip); });
    }

    executeTestCase("detectorStaysQuiet", []() {
        ModeDetector detector;
        std::vector<short> noise(20 * MODEM_RATE);
        unsigned int seed = 1;
        for (auto& sample : noise) sample = (short)((int)((seed = seed * 1103515245u + 12345u) >> 18) - 8192);
        detector.push(noise.data(), (int)noise.size()); // (off)
        detector.setEnabled(true);
        detector.push(noise.data(), (int)noise.size());
        bool result = checkTrue("heard a mode in noise", detector.heard().modeId == nullptr);
        std::fill(noise.begin(), noise.end(), (short)0);
        detector.push(noise.data(), (int)noise.size());
        result &= checkTrue("heard a mode in silence", detector.heard().modeId == nullptr);
        return result;
    });

    return testResult();
}
