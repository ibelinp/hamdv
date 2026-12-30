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
        // id, name, site, low and high Hz, weights, codec, speech and modem frame, end
        // (and for RADE with another receiver: that receiver, ID in reports)
        { "RADEV2", "RADE V2", Site::FREEDV_REPORTER, 0, 0, nullptr, nullptr, 0, 0, 0 },
        { "RADEV2N4IP", "RADE V2 N4IP", Site::FREEDV_REPORTER, 0, 0, "rade2_n4ip.bin", nullptr, 0, 0, 0, OpenRadeV2N4ipReceiver, "RADEV2" },
        { "NORAV2", "NORA V2", Site::HAMDV, 1100, 1900, "nora2.bin", OpenNoraV2Codec, 1920, 960, 6144 },
        { "MONDRIAN1", "MONDRIAN", Site::HAMDV, 350, 2650, "mondrian.bin", OpenMondrianCodec, 1920, 960, 2048 },
    };
    return modes;
}

VoiceMode const& VoiceModes::Default()
{
    return All().front();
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
