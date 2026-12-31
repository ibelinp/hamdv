//=========================================================================
// Name:            spectrum_scale.h
// Purpose:         Decides which levels the spectrum shows.
//
// License:
//
//  This program is free software; you can redistribute it and/or modify
//  it under the terms of the GNU Lesser General Public License version 2.1,
//  as published by the Free Software Foundation.  This program is
//  distributed in the hope that it will be useful, but WITHOUT ANY
//  WARRANTY; without even the implied warranty of MERCHANTABILITY or
//  FITNESS FOR A PARTICULAR PURPOSE.  See the GNU Lesser General Public
//  License for more details.
//
//  You should have received a copy of the GNU Lesser General Public License
//  along with this program; if not, see <http://www.gnu.org/licenses/>.
//
//=========================================================================

#ifndef SPECTRUM_SCALE_H
#define SPECTRUM_SCALE_H

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <vector>

#include "waterfall_levels.h"

// As chosen beside the spectrum, in dB: how far it's moved up (or down, below
// 0), and how much there is from top to bottom.
constexpr int SPECTRUM_MIN_SHIFT = -30;
constexpr int SPECTRUM_MAX_SHIFT = 50;
constexpr int SPECTRUM_MIN_RANGE = 20;
constexpr int SPECTRUM_MAX_RANGE = 80;
constexpr int SPECTRUM_DEFAULT_RANGE = 40;

// The spectrum has this many lines, always at the same heights, with half a
// row above the highest and below the lowest. The range is from the lowest to
// the highest: 10 dB from one to the next by default.
constexpr int SPECTRUM_LINES = 5;

// How high the spectrum is above the waterfall, in DIPs, until the bar between
// them is dragged; and the least.
constexpr int SPECTRUM_DEFAULT_HEIGHT = 170;
constexpr int SPECTRUM_MIN_HEIGHT = 90;
constexpr int SPECTRUM_MAX_HEIGHT = 2000;

// The nearest range with whole dB between the lines.
inline int spectrumWholeRange(int rangeDb)
{
    constexpr int ROWS = SPECTRUM_LINES - 1;
    return std::clamp((rangeDb + ROWS / 2) / ROWS * ROWS, SPECTRUM_MIN_RANGE, SPECTRUM_MAX_RANGE);
}

// The level of the spectrum's lowest line, given the above.
inline float spectrumBottomDb(int shiftDb, int rangeDb)
{
    return -(float)(shiftDb + rangeDb);
}

// With "Auto level" off, the waterfall's darkest colour is for this much above
// the bottom of the spectrum, for the two to always show the same signals. How
// much exactly is what looks the same as before it was turned off, within
// limits: what's off the spectrum is never to fill the waterfall.
constexpr int WATERFALL_DEFAULT_ABOVE_BOTTOM = 7;
constexpr int WATERFALL_MIN_ABOVE_BOTTOM = -8;
constexpr int WATERFALL_MAX_ABOVE_BOTTOM = 22;

inline int waterfallAboveBottomDb(float darkestDb, int shiftDb, int rangeDb)
{
    float above = darkestDb - spectrumBottomDb(shiftDb, rangeDb);
    if (!std::isfinite(above)) return WATERFALL_DEFAULT_ABOVE_BOTTOM;
    return (int)std::lround(std::clamp(above, (float)WATERFALL_MIN_ABOVE_BOTTOM, (float)WATERFALL_MAX_ABOVE_BOTTOM));
}

// How many spectrums can be averaged.
constexpr std::array<int, 4> SPECTRUM_AVERAGES = { 1, 2, 4, 8 };

// Averages the latest spectrums, for a calmer line.
class SpectrumAverage
{
public:
    // Adds one, and gives the average of up to numSpectrums of the latest.
    void add(const float* magDb, int numBins, int numSpectrums, std::vector<float>& average)
    {
        latest_.emplace_front(magDb, magDb + numBins);
        if (latest_.size() > MOST) latest_.pop_back();

        std::size_t count = std::min((std::size_t)std::max(numSpectrums, 1), latest_.size());
        average.assign((std::size_t)numBins, 0.0f);
        for (std::size_t spectrum = 0; spectrum < count; spectrum++)
        {
            for (std::size_t bin = 0; bin < average.size(); bin++) average[bin] += latest_[spectrum][bin] / (float)count;
        }
    }

private:
    static constexpr std::size_t MOST = (std::size_t)SPECTRUM_AVERAGES.back();
    std::deque<std::vector<float>> latest_;
};

// Moves the spectrum by itself to keep the noise near the bottom, as loud or
// quiet as the radio's audio may be.
class SpectrumScale
{
public:
    // Transmitting, for instance: where it is stays, but the noise is
    // measured afresh.
    void restart() { levels_.restart(); }

    // Takes the levels shown, of which bins [fromBin, toBin) are within the
    // radio's filter, every secs seconds.
    void update(const float* magDb, int fromBin, int toBin, float secs, int range)
    {
        if (toBin <= fromBin) return;
        float strongest = *std::max_element(magDb + fromBin, magDb + toBin);
        if (!(strongest > SILENCE_DB)) return; // no audio (or not a number)

        levels_.update(magDb, fromBin, toBin, secs);
        strongestDb_ = started_ ? std::max(strongest, strongestDb_ - FALL_DB_PER_SEC * secs) : strongest;

        // Strong signals matter more than the noise if they don't both fit.
        float wanted = std::max(levels_.noiseDb() - BELOW_NOISE_DB + (float)range, strongestDb_ + ABOVE_STRONGEST_DB);

        // In steps, for the scale to not move all the time.
        if (!started_ || range != range_ || std::fabs(wanted - topDb_) > STEP_DB)
        {
            topDb_ = std::round(wanted / STEP_DB) * STEP_DB;
        }
        range_ = range;
        started_ = true;
    }

    float topDb() const { return topDb_; }

    // The shift that shows the same, or shiftDb if there's been no audio.
    int shiftDbOr(int shiftDb) const
    {
        return started_ ? std::clamp(-(int)std::lround(topDb_), SPECTRUM_MIN_SHIFT, SPECTRUM_MAX_SHIFT) : shiftDb;
    }

private:
    static constexpr float SILENCE_DB = -200.0f;
    static constexpr float BELOW_NOISE_DB = 10.0f;
    static constexpr float ABOVE_STRONGEST_DB = 3.0f;
    static constexpr float FALL_DB_PER_SEC = 2.0f;
    static constexpr float STEP_DB = 5.0f;

    WaterfallLevels levels_;
    float strongestDb_ = 0.0f;
    float topDb_ = 0.0f;
    int range_ = 0;
    bool started_ = false;
};

#endif // SPECTRUM_SCALE_H
