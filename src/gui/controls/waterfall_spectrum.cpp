//=========================================================================
// Name:            waterfall_spectrum.cpp
// Purpose:         Works out the waterfall's rows from the received audio.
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

#include "waterfall_spectrum.h"

#include <algorithm>
#include <cassert>
#include <cmath>

namespace
{

float powerToDb(float power)
{
    // As modem_stats.c scales it.
    constexpr float FDMDV_SCALE = 825.0f;
    constexpr float FULL_SCALE = (float)(WaterfallSpectrum::WINDOW_SAMPLES / 2) * FDMDV_SCALE;
    constexpr float POWER_SCALE = 1.0f / (FULL_SCALE * FULL_SCALE);
    return 10.0f * std::log10(power * POWER_SCALE + 1e-24f);
}

// How much of an average the latest numNew samples are.
float averagingAmount(std::size_t numNew, float averagingSecs)
{
    return 1.0f - std::exp(-(float)numNew / (averagingSecs * (float)WaterfallSpectrum::SAMPLES_PER_SEC));
}

} // namespace

WaterfallSpectrum::WaterfallSpectrum()
    : fft_(kiss_fftr_alloc(FFT_SAMPLES, 0, nullptr, nullptr))
    , window_(WINDOW_SAMPLES)
    , fftIn_(FFT_SAMPLES, 0.0f)
    , fftOut_(NUM_BINS)
    , power_(NUM_BINS, 0.0f)
    , levels_(NUM_BINS)
    , slowPower_(NUM_BINS, 0.0f)
    , slowLevels_(NUM_BINS)
    , audio_(WINDOW_SAMPLES, 0.0f)
{
    assert(fft_ != nullptr);
    constexpr float TWO_PI = 6.2831853f;
    for (int i = 0; i < WINDOW_SAMPLES; i++)
    {
        window_[i] = 0.5f - 0.5f * std::cos(TWO_PI * (float)i / (float)WINDOW_SAMPLES);
    }
}

WaterfallSpectrum::~WaterfallSpectrum()
{
    kiss_fftr_free(fft_);
}

void WaterfallSpectrum::addSamples(const short* samples, int numSamples)
{
    if (numSamples <= 0) return;
    audio_.insert(audio_.end(), samples, samples + numSamples);

    constexpr std::size_t MOST = WINDOW_SAMPLES + MAX_PENDING_SAMPLES;
    if (audio_.size() > MOST)
    {
        audio_.erase(audio_.begin(), audio_.end() - (std::ptrdiff_t)MOST);
    }
}

void WaterfallSpectrum::clear()
{
    audio_.assign(WINDOW_SAMPLES, 0.0f);
    power_.assign(NUM_BINS, 0.0f);
    numSinceSilence_ = 0;
    partOfSample_ = 0;
}

int WaterfallSpectrum::numReady(float rowsPerSec) const
{
    double pending = (double)(audio_.size() - WINDOW_SAMPLES);
    return std::max(0, (int)((pending - partOfSample_) * rowsPerSec / SAMPLES_PER_SEC));
}

void WaterfallSpectrum::takeRows(int numRows, float rowsPerSec, int numPixels, float maxFHertz, std::vector<std::vector<float>>& rows)
{
    rows.resize((std::size_t)std::clamp(numRows, 0, numReady(rowsPerSec)));
    std::size_t pending = audio_.size() - WINDOW_SAMPLES;
    std::size_t from = 0;
    double end = partOfSample_;
    for (auto& row : rows)
    {
        end += (double)SAMPLES_PER_SEC / rowsPerSec;
        std::size_t to = std::min((std::size_t)end, pending);
        computeRow_(WINDOW_SAMPLES + to, to - from, numPixels, maxFHertz, row);
        from = to;
    }
    partOfSample_ = end - std::floor(end);
    audio_.erase(audio_.begin(), audio_.begin() + (std::ptrdiff_t)from);
}

std::vector<float> const& WaterfallSpectrum::slowLevels()
{
    // The quieter parts of noise, which the colours start from, are about this
    // much further down than averaged over longer.
    constexpr float QUIETER_DB = 1.0f;
    std::transform(slowPower_.begin(), slowPower_.end(), slowLevels_.begin(), [](float power) { return powerToDb(power) + QUIETER_DB; });
    return slowLevels_;
}

// How much of slowPower_ the next row's spectrum becomes, which the last numNew
// of its audio are new to.
float WaterfallSpectrum::slowAveragingAmount_(const float* audio, std::size_t numNew)
{
    // Complete silence, e.g. from squelch, says nothing about the noise that
    // comes back after it.
    numNew = std::min(numNew, (std::size_t)WINDOW_SAMPLES);
    if (std::all_of(audio + WINDOW_SAMPLES - numNew, audio + WINDOW_SAMPLES, [](float sample) { return sample == 0.0f; }))
    {
        numSinceSilence_ = 0;
        return 0.0f;
    }

    // Nor does audio that starts all of a sudden, which is a click at every
    // frequency, until that's no longer part of it. It's better than nothing
    // for the very first rows, though.
    // (Always slower than the rows, but no more than needed: until it has
    // followed audio that got quieter, that's black.)
    float amount = averagingAmount(numNew, averagingSecs_ + SLOW_AVERAGING_SECS - AVERAGING_SECS);
    numSinceSilence_ = std::min(numSinceSilence_ + numNew, (std::size_t)WINDOW_SAMPLES);
    if (numSinceSilence_ < WINDOW_SAMPLES) return numAveraged_ == 0 ? amount : 0.0f;

    // The first one replaces those, and the next few count for more.
    numAveraged_ = std::min(numAveraged_ + numNew, (std::size_t)SAMPLES_PER_SEC);
    return std::max(amount, (float)numNew / (float)numAveraged_);
}

void WaterfallSpectrum::computeRow_(std::size_t end, std::size_t numNew, int numPixels, float maxFHertz, std::vector<float>& row)
{
    const float* audio = &audio_[end - WINDOW_SAMPLES];
    for (int i = 0; i < WINDOW_SAMPLES; i++)
    {
        fftIn_[i] = audio[i] * window_[i];
    }
    kiss_fftr(fft_, fftIn_.data(), fftOut_.data());

    float amount = averagingAmount(numNew, averagingSecs_);
    float slowAmount = slowAveragingAmount_(audio, numNew);
    for (int bin = 0; bin < NUM_BINS; bin++)
    {
        float power = fftOut_[bin].r * fftOut_[bin].r + fftOut_[bin].i * fftOut_[bin].i;
        power_[bin] += (power - power_[bin]) * amount;
        slowPower_[bin] += (power - slowPower_[bin]) * slowAmount;
        levels_[bin] = powerToDb(power_[bin]);
    }

    row.resize((std::size_t)std::max(numPixels, 0));
    float binsPerPixel = maxFHertz * (float)FFT_SAMPLES / (float)SAMPLES_PER_SEC / (float)std::max(numPixels, 1);
    for (std::size_t pixel = 0; pixel < row.size(); pixel++)
    {
        float at = std::clamp(((float)pixel + 0.5f) * binsPerPixel, 0.0f, (float)(NUM_BINS - 1));
        int bin = std::min((int)at, NUM_BINS - 2);
        float level = levels_[bin] + (levels_[bin + 1] - levels_[bin]) * (at - (float)bin);
        if (binsPerPixel > 2.0f)
        {
            // Too few pixels for every value: the strongest, to not lose any
            // narrow signals in between.
            int from = std::max(0, (int)(at - binsPerPixel / 2));
            int to = std::min(NUM_BINS, (int)(at + binsPerPixel / 2) + 1);
            level = *std::max_element(levels_.begin() + from, levels_.begin() + to);
        }
        row[pixel] = level;
    }
}
