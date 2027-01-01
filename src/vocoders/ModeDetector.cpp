//=========================================================================
// Name:            ModeDetector.cpp
// Purpose:         Which digital voice mode is on the air, whatever mode
//                  FreeDV is set to.
//
// License:         BSD 2-clause, as the rest of FreeDV.
//=========================================================================

#include <algorithm>
#include <array>

#include "ModeDetector.h"
#include "dvdetect.h"

namespace {

struct Mode
{
    const char* id;
    const char* name;
};

// In the order of dvdetect.h.
constexpr std::array<Mode, DVD_MODES> MODES = {{
    { "RADEV1", "RADE V1" },
    { "RADEV2", "RADE V2" },
    { "NORAV1", "NORA V1" },
    { "NORAV2", "NORA V2" },
    { "MONDRIAN1", "MONDRIAN" },
    { "PACEV1", "PACE V1" },
}};

constexpr int BLOCK_SAMPLES = 160;

} // namespace

ModeDetector::ModeDetector()
    : mode_(DVD_NONE)
    , isNow_(false)
    , numSamples_(0)
    , endedAt_(0)
    , measuredAt_(0)
    , score_(0)
    , offsetHz_(0)
    , fadingAt_(0)
    , fadingHz_(0)
    , fastestFadingHz_(0)
{
    // empty
}

ModeDetector::~ModeDetector() = default;

void ModeDetector::Close::operator()(dvd* detector) const
{
    dvd_close(detector);
}

void ModeDetector::setEnabled(bool enabled)
{
    if (enabled != isEnabled())
    {
        detector_.reset(enabled ? dvd_open() : nullptr);
        reset();
    }
}

void ModeDetector::reset()
{
    if (detector_ && numSamples_ > 0) dvd_reset(detector_.get());
    mode_ = DVD_NONE;
    isNow_ = false;
    numSamples_ = 0;
    score_ = 0;
    fadingHz_ = 0;
    fastestFadingHz_ = 0;
}

void ModeDetector::push(const short* samples, int numSamples)
{
    constexpr float FULL_SCALE = 32768.0f;
    constexpr float LEAST_SCORE = 4.0f;                // (half of what a mode's called at)
    constexpr long long MEASURED_SAMPLES = MODEM_SAMPLE_RATE / 2; // it comes and goes with fading
    constexpr long long FADING_SAMPLES = MODEM_SAMPLE_RATE * 3;
    std::array<float, BLOCK_SAMPLES> block;

    if (!detector_) return;
    while (numSamples > 0)
    {
        int count = std::min(numSamples, BLOCK_SAMPLES);
        std::transform(samples, samples + count, block.begin(), [](short sample) { return sample / FULL_SCALE; });
        dvd_push(detector_.get(), block.data(), count);
        samples += count;
        numSamples -= count;
        numSamples_ += count;

        dvd_state state = dvd_get(detector_.get());
        if (state.mode == DVD_NONE)
        {
            if (isNow_)
            {
                isNow_ = false;
                endedAt_ = numSamples_;
            }
            else if (numSamples_ - endedAt_ > (long long)REMEMBER_SECONDS * MODEM_SAMPLE_RATE)
            {
                mode_ = DVD_NONE;
            }
            continue;
        }

        bool isOther = state.mode != mode_;
        if (isOther)
        {
            score_ = 0;
            fadingHz_ = 0;
            fastestFadingHz_ = 0;
        }
        mode_ = state.mode;
        isNow_ = true;
        if (state.score >= LEAST_SCORE && (score_ == 0 || state.score >= score_ || numSamples_ - measuredAt_ > MEASURED_SAMPLES))
        {
            score_ = state.score;
            offsetHz_ = state.tune;
            measuredAt_ = numSamples_;
        }

        // (The last one stays for a moment when it's too weak to tell.)
        if (state.fade > 0 || numSamples_ - fadingAt_ > FADING_SAMPLES)
        {
            fadingHz_ = state.fade;
            fastestFadingHz_ = state.fade > 0 ? state.fade_top : 0;
            fadingAt_ = numSamples_;
        }
    }
}

ModeDetector::Heard ModeDetector::heard() const
{
    Heard heard{};
    if (mode_ != DVD_NONE)
    {
        heard.modeId = MODES.at(mode_).id;
        heard.name = MODES.at(mode_).name;
        heard.isNow = isNow_;
        heard.secondsAgo = isNow_ ? 0 : (int)((numSamples_ - endedAt_) / MODEM_SAMPLE_RATE);
        heard.hasMeasurements = score_ > 0;
        heard.score = score_;
        heard.offsetHz = offsetHz_;
        heard.fadingHz = fadingHz_;
        heard.fastestFadingHz = fastestFadingHz_;
    }
    return heard;
}
