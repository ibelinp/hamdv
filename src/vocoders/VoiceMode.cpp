//=========================================================================
// Name:            VoiceMode.cpp
// Purpose:         The list of digital voice modes.
//
// License:         BSD 2-clause, as the rest of FreeDV.
//=========================================================================

#include <cstdio>

#include "IRadeReceiver.h"
#include "IVoiceCodec.h"
#include "VoiceCodecs.h"
#include "VoiceMode.h"

namespace {

std::string& weightsDir()
{
    static std::string dir;
    return dir;
}

std::string weightsPath(VoiceMode const& mode)
{
    return weightsDir() + "/" + mode.weightsFile;
}

} // namespace

std::vector<VoiceMode> const& VoiceModes::All()
{
    using Site = VoiceMode::Site;

    // To add a mode, see README.md.
    static const std::vector<VoiceMode> modes = {
        // id, name, site, colour, summary, description, low and high Hz, weights, codec, speech and modem frame, end
        // (and for RADE with another receiver: that receiver, ID in reports)
        { "NORAV2", "NORA V2", Site::HAMDV, 0xFF3B57,
          "Weak signals, 800 Hz",
          "Gets through on weak signals and in narrow spaces. 800 Hz wide (99% of the power). Click again for NORA V1.",
          1100, 1900, "nora2.bin", OpenNoraV2Codec, 1920, 960, 6144 },
        { "NORAV1", "NORA V1", Site::HAMDV, 0xFF3B57,
          "The first NORA, 1400 Hz",
          "For talking to stations that only have NORA V1, which can't hear V2. 1.42 kHz wide (99% of the power). Click again for NORA V2.",
          800, 2200, "nora.bin", OpenNoraV1Codec, 1920, 960, 2048, nullptr, nullptr, false, "NORAV2" },
        { "PACEV1", "PACE V1", Site::HAMDV, 0x4D88FF,
          "Very weak, 600 Hz",
          "For the weakest signals, and the narrowest. 600 Hz wide. Your voice arrives a little later than in the other modes.",
          1200, 1800, "pace.bin", OpenPaceCodec, 1920, 960, 14400 },
        { "MONDRIAN1", "MONDRIAN", Site::HAMDV, 0xA96BFF,
          "Best sound, 2600 Hz",
          "Sounds best, when there's room and a good signal. 2.32 kHz wide (99% of the power), or 2.58 kHz at -26 dB.",
          350, 2650, "mondrian.bin", OpenMondrianCodec, 1920, 960, 2048 },
        { "RADEV2N4IP", "RADE V2 N4IP", Site::FREEDV_REPORTER, 0xD6FF3D,
          "Neural receiver, 820 Hz",
          "RADE V2, received with N4IP's neural receiver. 820 Hz wide (99% of the power). Click again for RADE's own receiver.",
          1060, 1880, "rade2_n4ip.bin", nullptr, 0, 0, 0, OpenRadeV2N4ipReceiver, "RADEV2" },
        { "RADEV2", "RADE V2", Site::FREEDV_REPORTER, 0xD6FF3D,
          "FreeDV, 820 Hz",
          "For talking to FreeDV stations. 820 Hz wide (99% of the power). Click again for N4IP's neural receiver.",
          1060, 1880, nullptr, nullptr, 0, 0, 0, nullptr, nullptr, false, "RADEV2N4IP" },
        { "ESCHER1", "ESCHER", Site::HAMDV, 0x1FD48F,
          "FM radios, VHF and UHF",
          "For FM on VHF and UHF, in a 12.5 kHz channel. Receive with the squelch open. Transmit into the radio's data input.",
          400, 2070, "escher.bin", OpenEscherCodec, 1920, 960, 2880, nullptr, nullptr, true },
    };
    return modes;
}

VoiceMode const& VoiceModes::Default()
{
    return *Find("RADEV2");
}

VoiceMode const* VoiceModes::Find(std::string const& id)
{
    for (auto& mode : All())
    {
        if (id == mode.id) return &mode;
    }
    return nullptr;
}

void VoiceModes::SetWeightsDir(std::string const& dir)
{
    weightsDir() = dir;
}

bool VoiceModes::IsAvailable(VoiceMode const& mode)
{
    if (mode.weightsFile == nullptr) return true;

    FILE* file = fopen(weightsPath(mode).c_str(), "rb");
    if (file == nullptr) return false;
    fclose(file);
    return true;
}

std::unique_ptr<IVoiceCodec> VoiceModes::OpenCodec(VoiceMode const& mode)
{
    return mode.isRade() ? nullptr : mode.openCodec(weightsPath(mode));
}

std::unique_ptr<IRadeReceiver> VoiceModes::OpenRadeReceiver(VoiceMode const& mode)
{
    return mode.openRadeReceiver == nullptr ? nullptr : mode.openRadeReceiver(weightsPath(mode));
}
