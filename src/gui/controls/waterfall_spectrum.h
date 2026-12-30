//=========================================================================
// Name:            waterfall_spectrum.h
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

#ifndef WATERFALL_SPECTRUM_H
#define WATERFALL_SPECTRUM_H

#include <algorithm>
#include <cstddef>
#include <vector>

#include "../../pipeline/kiss_fftr.h"

// The spectrum the other displays share has a value every 7.8 Hz, averaged over
// several blocks of audio, which looks blocky and smeared as a waterfall. This
// works out finer rows, as many as there are pixels for, from the audio itself.
class WaterfallSpectrum
{
public:
    static constexpr int SAMPLES_PER_SEC = 8000;

    // How much audio each row looks at (0.256 s): longer tells closer
    // frequencies apart, shorter shows quicker changes.
    static constexpr int WINDOW_SAMPLES = 2048;

    // Rows are averaged with the ones just before over about this long, to
    // take the graininess out of the noise.
    static constexpr float AVERAGING_SECS = 0.12f;

    // How long the spectrum that the colours are chosen by is averaged over.
    static constexpr float SLOW_AVERAGING_SECS = 0.25f;

    // Padding the audio with silence puts the values closer together, for
    // smooth shapes rather than steps.
    static constexpr int FFT_SAMPLES = 2 * WINDOW_SAMPLES;
    static constexpr int NUM_BINS = FFT_SAMPLES / 2 + 1;

    WaterfallSpectrum();
    ~WaterfallSpectrum();
    WaterfallSpectrum(const WaterfallSpectrum&) = delete;
    WaterfallSpectrum& operator=(const WaterfallSpectrum&) = delete;

    // Adds audio, at SAMPLES_PER_SEC.
    void addSamples(const short* samples, int numSamples);

    // Forgets all audio so far, e.g. from before transmitting. (Not
    // slowLevels(): what's received afterwards is most likely much the same.)
    void clear();

    // How many rows the audio waiting is enough for.
    int numReady(float rowsPerSec) const;

    // Works out the next numRows rows, or as many as there's audio for: oldest
    // first, each with numPixels levels in dB from 0 Hz to maxFHertz. Every row
    // is the same length of time after the one before, however the audio came in.
    // Levels are on the scale of modem_stats_get_rx_spectrum(): signals are as
    // strong as there, and noise is 3 dB weaker.
    void takeRows(int numRows, float rowsPerSec, int numPixels, float maxFHertz, std::vector<std::vector<float>>& rows);

    // How many spectrums the spectrum above the waterfall averages (at least 1).
    // More makes for smoother rows here too.
    void setNumAveraging(int numSpectrums) { averagingSecs_ = AVERAGING_SECS * 0.5f * (float)(std::max(numSpectrums, 1) + 1); }

    // The spectrum up to the last row, averaged for longer, for the colours to
    // follow (see WaterfallLevels): NUM_BINS levels in dB, from 0 Hz to half
    // of SAMPLES_PER_SEC. It rises about as quickly as the rows do and falls
    // more slowly, so rows are never far brighter than it, and it stays as it
    // was through complete silence and while transmitting.
    std::vector<float> const& slowLevels();

private:
    // Audio waiting for more than this is skipped.
    static constexpr int MAX_PENDING_SAMPLES = SAMPLES_PER_SEC;

    float slowAveragingAmount_(const float* audio, std::size_t numNew);
    void computeRow_(std::size_t end, std::size_t numNew, int numPixels, float maxFHertz, std::vector<float>& row);

    kiss_fftr_cfg fft_;
    std::vector<float> window_;
    std::vector<float> fftIn_;
    std::vector<kiss_fft_cpx> fftOut_;
    std::vector<float> power_;  // averaged
    std::vector<float> levels_; // in dB
    std::vector<float> slowPower_;
    std::size_t numSinceSilence_ = 0; // samples (at most WINDOW_SAMPLES)
    std::size_t numAveraged_ = 0;     // samples in slowPower_
    std::vector<float> slowLevels_;

    float averagingSecs_ = AVERAGING_SECS;

    // The last WINDOW_SAMPLES already shown, then the ones still to be.
    std::vector<float> audio_;

    // How far past those the last row really ended, less than a sample.
    double partOfSample_ = 0;
};

#endif // WATERFALL_SPECTRUM_H
