//=========================================================================
// Name:            VoiceMode.h
// Purpose:         The list of digital voice modes. Everything that differs
//                  between modes is here; the rest of FreeDV asks this.
//
// License:         BSD 2-clause, as the rest of FreeDV.
//=========================================================================

#ifndef VOCODERS__VOICE_MODE_H
#define VOCODERS__VOICE_MODE_H

#include <memory>
#include <string>
#include <vector>

class IRadeReceiver;
class IVoiceCodec;

struct VoiceMode
{
    // Where stations using a mode are at home. Only FreeDV Reporter's modes are
    // ever reported there. The HamDV map takes them all.
    enum class Site
    {
        FREEDV_REPORTER, // qso.freedv.org
        HAMDV            // hamdv.rfcake.com
    };

    const char* id;     // saved in the configuration, and sent in reports unless there's a reportedId
    const char* name;   // shown to the user
    Site site;
    unsigned int color; // 0xRRGGBB, as on the HamDV map

    // What it's for and how wide it is, shown below its name, and in full
    // when it's pointed at.
    const char* summary;
    const char* description;

    // The part of the band the signal takes up, for the spectrum and
    // waterfall. Both 0: not marked.
    float lowHz;
    float highHz;

    const char* weightsFile; // nullptr: needs none

    // The rest, up to maxTxEndSamples, isn't used by RADE, which
    // FreeDVInterface runs itself (openCodec is nullptr).
    std::unique_ptr<IVoiceCodec> (*openCodec)(std::string const& weightsPath);

    // Speech and modem samples in the mode's own frame.
    int speechFrameSamples;
    int modemFrameSamples;

    // The most modem samples that still follow once the operator stops
    // talking (the last frames, callsign and end marker).
    int maxTxEndSamples;

    // RADE with another receiver than its own. On the air it's the same, so
    // it's reported as what it's received by everyone else as.
    std::unique_ptr<IRadeReceiver> (*openRadeReceiver)(std::string const& weightsPath) = nullptr;
    const char* reportedId = nullptr;

    // Goes through an FM radio rather than a sideband one: there's no tuning
    // within what's received.
    bool isFm = false;

    // ID of the mode, further up in the list, that it has a button together
    // with.
    const char* sharesButtonWith = nullptr;

    bool isRade() const { return openCodec == nullptr; }
    const char* reportId() const { return reportedId != nullptr ? reportedId : id; }
};

namespace VoiceModes
{
    // In the order they're shown.
    std::vector<VoiceMode> const& All();

    // RADE V2, which is always available.
    VoiceMode const& Default();

    // nullptr if there's no such mode in this build.
    VoiceMode const* Find(std::string const& id);

    // The folder with the weights files. Set once, before anything below.
    void SetWeightsDir(std::string const& dir);

    // Whether the mode's weights file is there.
    bool IsAvailable(VoiceMode const& mode);

    // nullptr if the weights can't be used.
    std::unique_ptr<IVoiceCodec> OpenCodec(VoiceMode const& mode);
    std::unique_ptr<IRadeReceiver> OpenRadeReceiver(VoiceMode const& mode);
}

#endif // VOCODERS__VOICE_MODE_H
