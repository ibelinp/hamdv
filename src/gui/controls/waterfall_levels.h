//=========================================================================
// Name:            waterfall_levels.h
// Purpose:         Decides which levels the waterfall's colours stand for.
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

#ifndef WATERFALL_LEVELS_H
#define WATERFALL_LEVELS_H

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

// The waterfall's contrast, as chosen in Settings: none (0) shows a wide range
// of levels, for strong and weak signals alike, and full (100) a narrow one,
// where the weakest ones stand out most.
constexpr int WATERFALL_MIN_CONTRAST = 0;
constexpr int WATERFALL_MAX_CONTRAST = 100;
constexpr int WATERFALL_DEFAULT_CONTRAST = 50;

inline float waterfallRangeDb(int contrast)
{
    constexpr float WIDEST_DB = 60.0f;
    constexpr float NARROWEST_DB = 15.0f;
    float amount = (float)std::clamp(contrast, WATERFALL_MIN_CONTRAST, WATERFALL_MAX_CONTRAST) / (float)WATERFALL_MAX_CONTRAST;
    return WIDEST_DB + (NARROWEST_DB - WIDEST_DB) * amount;
}

// How bright to show a level, from 0 to 255, given the one that the darkest
// colour stands for and how much further up the brightest one is.
inline int waterfallIntensity(float db, float darkestDb, float rangeDb)
{
    float amount = (db - darkestDb) / rangeDb;
    if (!(amount > 0.0f)) return 0; // (or not a number)
    return (int)(std::min(amount, 1.0f) * 255.0f);
}

// Follows the level of the noise, for the colours to start from. (Starting
// from the strongest signal instead turned everything else black whenever
// there was a strong one.)
class WaterfallLevels
{
public:
    // The spectrum is about to start again from nothing, e.g. after
    // transmitting.
    void restart() { settlingSecs_ = SETTLING_SECS; }

    // Takes the next row's levels, in bins [fromBin, toBin).
    void update(const float* magDb, int fromBin, int toBin, float rowSecs)
    {
        if (toBin <= fromBin) return;
        levels_.clear();
        for (int i = fromBin; i < toBin; i++)
        {
            levels_.push_back(magDb[i] > SILENCE_DB ? magDb[i] : SILENCE_DB); // (or not a number)
        }

        // Noise is what most of the band has at least, unless a signal fills
        // most of it. The quietest part of the band stays clear of signals,
        // but can be far below the noise, outside the radio's filter. So how
        // far apart those two are is learned while there's no wide signal, and
        // the noise then followed by the quietest part.
        mostOfLoudestDb_ = percentile_(0.85f);
        float quartile = leaveOutBeyondFilter_(percentile_(0.25f));
        float quietest = percentile_(0.05f);
        if (quartile <= SILENCE_DB)
        {
            // No audio at all, which says nothing about what's to come.
            *this = WaterfallLevels();
            return;
        }
        quartileDb_ = quartile;
        if (quartile < HARDLY_ANY_AUDIO_DB)
        {
            // Nor does the sound device's own hiss, with the radio off or its
            // level all the way down: once the radio's noise arrives, it would
            // be taken for a signal as wide as the band.
            learned_ = false;
            settlingSecs_ = SETTLING_SECS;
        }

        float fall = 0;
        if (settlingSecs_ > 0)
        {
            settlingSecs_ -= rowSecs;
            quietestDb_ = quietest;
        }
        else
        {
            float change = (quietest - quietestDb_) * std::min(1.0f, rowSecs);
            if (quietest < quietestDb_ - JITTER_DB) fall = -change;
            quietestDb_ += change;
        }

        // They move apart slowly, as a signal would do that too, except when
        // it's the quietest part that moved: that's a narrower filter.
        float above = quartile - quietest;
        if (!learned_) aboveQuietestDb_ = above;
        else if (above < aboveQuietestDb_) aboveQuietestDb_ += (above - aboveQuietestDb_) * std::min(1.0f, rowSecs);
        else aboveQuietestDb_ = std::min(above, aboveQuietestDb_ + fall + WIDEN_DB_PER_SEC * rowSecs);

        if (settlingSecs_ <= 0) learned_ = true;
    }

    // Whether there's been any audio, and whether for long enough to tell the
    // noise.
    bool hasLevels() const { return quartileDb_ > SILENCE_DB; }
    bool hasLearned() const { return hasLevels() && learned_; }

    // How bright to show a level, from 0 to 255.
    int intensity(float db, int contrast) const
    {
        float range = waterfallRangeDb(contrast);
        return waterfallIntensity(db, darkestDb(range), range);
    }

    // The level that the darkest colour stands for.
    float darkestDb(float range) const
    {
        // Whatever the noise was taken for, most of the band is never shown in
        // the very brightest colours, where nothing in it could be told apart.
        float darkest = std::max(noiseDb() - BELOW_NOISE_DB, quartileDb_ - MOST_OF_BAND_AMOUNT * range);
        if (narrowFilter_)
        {
            // (Should it be a strong signal after all, it's still seen.)
            darkest = std::min(darkest, quartileDb_ - NARROW_FILTER_AMOUNT * range);
        }
        // Nor is a strong signal, unless it's a narrow one.
        return std::max(darkest, mostOfLoudestDb_ - STRONG_SIGNAL_AMOUNT * range);
    }

    float noiseDb() const { return quietestDb_ + aboveQuietestDb_; }

private:
    static constexpr float SETTLING_SECS = 3.0f;
    static constexpr float WIDEN_DB_PER_SEC = 0.05f;
    static constexpr float JITTER_DB = 3.0f;
    static constexpr float SILENCE_DB = -200.0f;
    static constexpr float HARDLY_ANY_AUDIO_DB = -65.0f;
    static constexpr float BELOW_NOISE_DB = 3.0f;
    static constexpr float MOST_OF_BAND_AMOUNT = 0.65f;
    static constexpr float NARROW_FILTER_AMOUNT = 0.35f;
    static constexpr float STRONG_SIGNAL_AMOUNT = 0.85f;
    static constexpr float FILTER_DEPTH_DB = 30.0f;
    static constexpr float FILTER_DEPTH_TO_STAY_DB = 25.0f;
    static constexpr float NARROWEST_FILTER = 0.05f; // of the band

    // With the radio's filter set narrow, more than a quarter of the band is
    // beyond its edges, where there's next to nothing. Taking that for the
    // noise turned all of the real noise white. Leaves only what's within the
    // filter in levels_ then, and returns the quartile of what's left.
    float leaveOutBeyondFilter_(float quartile)
    {
        bool isNarrow = false;
        float within = quartile;
        if (quartile > SILENCE_DB && quartile < HARDLY_ANY_AUDIO_DB)
        {
            auto end = std::partition(levels_.begin(), levels_.end(), [](float db) { return db >= HARDLY_ANY_AUDIO_DB; });
            auto numWithin = (std::size_t)(end - levels_.begin());
            if ((float)numWithin >= NARROWEST_FILTER * (float)levels_.size())
            {
                std::vector<float> all = levels_;
                levels_.resize(numWithin);
                within = percentile_(0.25f);
                isNarrow = within - quartile >= (narrowFilter_ ? FILTER_DEPTH_TO_STAY_DB : FILTER_DEPTH_DB);
                if (!isNarrow) levels_ = std::move(all);
            }
        }
        if (isNarrow != narrowFilter_)
        {
            // What was learned was about another part of the band.
            narrowFilter_ = isNarrow;
            learned_ = false;
            settlingSecs_ = SETTLING_SECS;
        }
        return isNarrow ? within : quartile;
    }

    float percentile_(float amount)
    {
        auto at = levels_.begin() + (std::ptrdiff_t)(amount * (float)(levels_.size() - 1));
        std::nth_element(levels_.begin(), at, levels_.end());
        return *at;
    }

    std::vector<float> levels_;
    float quartileDb_ = SILENCE_DB;
    float mostOfLoudestDb_ = SILENCE_DB;
    bool narrowFilter_ = false;
    float quietestDb_ = 0.0f;
    float aboveQuietestDb_ = 0.0f;
    bool learned_ = false;
    float settlingSecs_ = SETTLING_SECS;
};

#endif // WATERFALL_LEVELS_H
