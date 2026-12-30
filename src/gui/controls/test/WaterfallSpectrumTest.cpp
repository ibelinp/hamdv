#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

#include "../waterfall_levels.h"
#include "../waterfall_spectrum.h"
#include "../../../test/UnitTestCommon.h"

namespace {

constexpr float MAX_F = 3000.0f;
constexpr int WIDTH = 1200;
using Rows = std::vector<std::vector<float>>;

std::vector<short> tone(float freqHz, float amplitude, int numSamples)
{
    std::vector<short> samples((std::size_t)numSamples);
    for (int i = 0; i < numSamples; i++)
    {
        samples[i] = (short)(amplitude * std::cos(6.2831853 * freqHz * i / WaterfallSpectrum::SAMPLES_PER_SEC));
    }
    return samples;
}

// Adds the samples and spreads them over numRows rows.
void show(WaterfallSpectrum& spectrum, std::vector<short> const& samples, int numRows, int width, Rows& rows)
{
    spectrum.addSamples(samples.data(), (int)samples.size());
    spectrum.takeRows(numRows, (float)(numRows * WaterfallSpectrum::SAMPLES_PER_SEC) / (float)samples.size(), width, MAX_F, rows);
}

int peakAt(std::vector<float> const& row)
{
    return (int)(std::max_element(row.begin(), row.end()) - row.begin());
}

bool toneShowsAtItsFrequency()
{
    bool result = true;
    for (int width : { 300, 1200, 2400 })
    {
        for (float freq : { 300.0f, 1500.0f, 2700.0f })
        {
            WaterfallSpectrum spectrum;
            auto samples = tone(freq, 8000, 4000);
            Rows rows;
            show(spectrum, samples, 1, width, rows);
            float shown = ((float)peakAt(rows[0]) + 0.5f) * MAX_F / (float)width;
            result &= std::fabs(shown - freq) <= std::max(3.0f, MAX_F / (float)width);
        }
    }
    return result;
}

// Too close together for the spectrum the other displays use.
bool tellsCloseTonesApart()
{
    auto samples = tone(1500, 4000, 4000);
    auto other = tone(1512, 4000, 4000);
    for (std::size_t i = 0; i < samples.size(); i++) samples[i] = (short)(samples[i] + other[i]);
    WaterfallSpectrum spectrum;
    Rows rows;
    show(spectrum, samples, 1, WIDTH, rows);
    auto at = [&](float freq) { return rows[0][(std::size_t)(freq / MAX_F * WIDTH)]; };
    return at(1506) < at(1500) - 6 && at(1506) < at(1512) - 6;
}

bool rowsFollowTime()
{
    // Quiet, then a tone: only the later rows have it, stronger and stronger.
    std::vector<short> samples(2000, 0);
    auto loud = tone(1000, 8000, 2000);
    samples.insert(samples.end(), loud.begin(), loud.end());
    WaterfallSpectrum spectrum;
    Rows rows;
    show(spectrum, samples, 4, WIDTH, rows);
    std::size_t x = WIDTH / 3;
    return rows.size() == 4 && rows[1][x] < -100 && rows[2][x] > rows[1][x] + 30 && rows[3][x] > rows[2][x];
}

bool noNewAudioGivesNoRows()
{
    WaterfallSpectrum spectrum;
    Rows rows;
    show(spectrum, tone(1000, 8000, 3000), 3, WIDTH, rows);
    bool result = rows.size() == 3 && spectrum.numReady(30) == 0;
    spectrum.takeRows(3, 30, WIDTH, MAX_F, rows);
    return result && rows.empty();
}

// The rows are the same whether the audio comes evenly or in bursts.
bool burstsMakeNoDifference()
{
    std::mt19937 random(2);
    std::normal_distribution<float> normal(0, 1000);
    std::vector<short> samples(24000);
    for (auto& sample : samples) sample = (short)normal(random);

    Rows results[2];
    for (int bursts : { 0, 1 })
    {
        WaterfallSpectrum spectrum;
        Rows rows;
        const int sizes[] = { 10, 1700, 0, 333, 900 };
        for (int at = 0, block = 0; at < (int)samples.size(); block++)
        {
            int count = std::min(bursts ? sizes[block % 5] : 160, (int)samples.size() - at);
            spectrum.addSamples(&samples[(std::size_t)at], count);
            at += count;
            spectrum.takeRows(100, 30, 50, MAX_F, rows);
            results[bursts].insert(results[bursts].end(), rows.begin(), rows.end());
        }
    }
    return results[0].size() >= 89 && results[0].size() <= 90 && results[0] == results[1];
}

bool clearingForgetsTheAudio()
{
    WaterfallSpectrum spectrum;
    auto samples = tone(1000, 8000, 30000); // (more than it keeps)
    spectrum.addSamples(samples.data(), (int)samples.size());
    bool result = spectrum.numReady(30) == 30;
    spectrum.clear();
    result &= spectrum.numReady(30) == 0;
    Rows rows;
    show(spectrum, std::vector<short>(300, 0), 3, WIDTH, rows);
    return result && *std::max_element(rows[0].begin(), rows[0].end()) < -100;
}

// Full scale as in modem_stats.c, whose window is half as long and so takes in
// twice the noise.
bool noiseIsThreeDbBelowTheOtherDisplays()
{
    std::mt19937 random(1);
    std::normal_distribution<float> normal(0, 1000);
    WaterfallSpectrum spectrum;
    Rows rows;
    double power = 0;
    int count = 0;
    for (int block = 0; block < 60; block++)
    {
        std::vector<short> samples(2048);
        for (auto& sample : samples) sample = (short)normal(random);
        show(spectrum, samples, 1, WIDTH, rows);
        for (int x = 100; x < WIDTH; x++, count++) power += std::pow(10.0, rows[0][x] / 10.0);
    }
    // 1024 samples, of which the window keeps 3/8 of the power.
    double expected = 10 * std::log10(1000.0 * 1000.0 * 1024 * 0.375) - 20 * std::log10(512 * 825.0) - 3;
    return std::fabs(10 * std::log10(power / count) - expected) < 0.7;
}

bool oddSizesAreHarmless()
{
    WaterfallSpectrum spectrum;
    Rows rows;
    spectrum.addSamples(nullptr, 0);
    spectrum.takeRows(0, 30, WIDTH, MAX_F, rows);
    bool result = rows.empty();
    spectrum.takeRows(-1, 30, WIDTH, MAX_F, rows);
    result &= rows.empty();
    std::vector<short> samples(800, 100);
    show(spectrum, samples, 1, 0, rows);
    result &= rows.size() == 1 && rows[0].empty();
    show(spectrum, samples, 1, 1, rows);
    result &= rows.size() == 1 && rows[0].size() == 1;
    spectrum.addSamples(samples.data(), (int)samples.size());
    spectrum.takeRows(1, 10, 10, 100000.0f, rows);
    return result && rows.size() == 1 && rows[0].size() == 10;
}


std::vector<short> noise(float amplitude, float secs)
{
    static std::mt19937 random(5);
    std::normal_distribution<float> spread(0.0f, amplitude);
    std::vector<short> samples((std::size_t)(secs * WaterfallSpectrum::SAMPLES_PER_SEC));
    for (short& sample : samples) sample = (short)std::lround(spread(random));
    return samples;
}

// Shows the audio as the waterfall does, and returns how bright its brightest
// and last rows are on average.
struct Brightness { float most; float last; };
Brightness brightnessOf(std::vector<std::vector<short>> const& parts)
{
    constexpr int FROM = 200 * WIDTH / (int)MAX_F;
    constexpr int TO = 2800 * WIDTH / (int)MAX_F;
    constexpr int BINS_PER_KHZ = WaterfallSpectrum::FFT_SAMPLES / (WaterfallSpectrum::SAMPLES_PER_SEC / 1000);
    constexpr int NUM_NEW = WaterfallSpectrum::SAMPLES_PER_SEC / 30;
    WaterfallSpectrum spectrum;
    WaterfallLevels levels;
    Rows rows;
    Brightness result = { 0.0f, 0.0f };
    for (auto const& part : parts)
    {
        for (std::size_t at = 0; at + NUM_NEW <= part.size(); at += NUM_NEW)
        {
            spectrum.addSamples(&part[at], NUM_NEW);
            spectrum.takeRows(spectrum.numReady(60), 60, WIDTH, MAX_F, rows);
            levels.update(spectrum.slowLevels().data(), BINS_PER_KHZ / 5, BINS_PER_KHZ * 14 / 5, 1.0f / 30);
            for (auto const& row : rows)
            {
                float sum = 0;
                for (int i = FROM; i < TO; i++) sum += (float)levels.intensity(row[i], WATERFALL_DEFAULT_CONTRAST);
                result.last = sum / (float)(TO - FROM);
                result.most = std::max(result.most, result.last);
            }
        }
    }
    return result;
}

// Squelch, or a program that stops playing: rows used to turn all white as
// the audio stopped, and again when it came back.
bool gapsAreNotWhite()
{
    bool result = true;
    for (float gapSecs : { 0.1f, 0.4f, 1.5f, 5.0f })
    {
        for (float gapAmplitude : { 0.0f, 0.6f }) // (complete silence, and next to it)
        {
            for (float amplitude : { 20.0f, 1000.0f })
            {
                Brightness brightness = brightnessOf({ noise(amplitude, 4), noise(gapAmplitude, gapSecs), noise(amplitude, 3) });
                result &= brightness.most < 130 && brightness.last > 15 && brightness.last < 70;
            }
        }
    }
    return result;
}

bool completeSilenceKeepsTheLevels()
{
    WaterfallSpectrum spectrum;
    Rows rows;
    show(spectrum, noise(1000, 1), 60, WIDTH, rows);
    std::vector<float> before = spectrum.slowLevels();
    show(spectrum, noise(0, 1), 60, WIDTH, rows);
    bool result = spectrum.slowLevels() == before;
    spectrum.clear();
    result &= spectrum.slowLevels() == before;
    return result;
}

// Noise from 350 to 2650 Hz only, as strong as a good signal.
std::vector<short> wideSignal(float secs)
{
    static std::mt19937 random(6);
    std::uniform_real_distribution<float> anyPhase(0.0f, 6.2831853f);
    std::vector<float> sum((std::size_t)(secs * WaterfallSpectrum::SAMPLES_PER_SEC));
    for (float freqHz = 350; freqHz < 2650; freqHz += 2.7f)
    {
        float phase = anyPhase(random);
        for (std::size_t i = 0; i < sum.size(); i++)
        {
            sum[i] += 150 * std::cos(6.2831853f * freqHz * (float)i / WaterfallSpectrum::SAMPLES_PER_SEC + phase);
        }
    }
    return std::vector<short>(sum.begin(), sum.end());
}

// "Average": more of it makes noise smoother, and just as bright.
bool averagingMakesNoiseSmoother()
{
    bool result = true;
    float lastSpread = 1000;
    for (int numSpectrums : { 1, 2, 4, 8 })
    {
        WaterfallSpectrum spectrum;
        spectrum.setNumAveraging(numSpectrums);
        Rows rows;
        float sum = 0;
        float squares = 0;
        int count = 0;
        for (int second = 0; second < 20; second++)
        {
            show(spectrum, noise(200, 1), 40, WIDTH, rows);
            if (second < 5) continue; // (for the average to fill up)
            for (int i = 200; i < 1000; i++, count++)
            {
                float level = rows.back()[i];
                sum += level;
                squares += level * level;
            }
        }
        float mean = sum / (float)count;
        float spread = std::sqrt(squares / (float)count - mean * mean);
        result &= spread < 0.9f * lastSpread;
        lastSpread = spread;
    }
    return result;
}

// Another station, nearly as wide as the band, may answer as soon as we stop
// transmitting. That isn't to be taken for the noise.
bool transmittingChangesNoColours()
{
    constexpr int NUM_NEW = WaterfallSpectrum::SAMPLES_PER_SEC / 10;
    bool result = true;
    for (bool isAnswered : { false, true })
    {
        WaterfallSpectrum spectrum;
        WaterfallLevels levels;
        Rows rows;
        auto receive = [&](std::vector<short> const& samples, float least, float most) {
            for (std::size_t at = 0; at + NUM_NEW <= samples.size(); at += NUM_NEW)
            {
                spectrum.addSamples(&samples[at], NUM_NEW);
                spectrum.takeRows(6, 60, WIDTH, MAX_F, rows);
                levels.update(spectrum.slowLevels().data(), 102, 1433, 0.1f);
                float sum = 0;
                for (int i = 200; i < 1000; i++) sum += (float)levels.intensity(rows.back()[i], WATERFALL_DEFAULT_CONTRAST);
                if (at >= 5 * NUM_NEW) result &= sum / 800 > least && sum / 800 < most;
            }
        };
        receive(noise(100, 10), 10, 70);
        levels.restart();
        spectrum.clear();
        levels.update(spectrum.slowLevels().data(), 102, 1433, 0.1f); // (No audio has come in yet.)
        std::vector<short> after = noise(100, 5);
        if (isAnswered)
        {
            std::vector<short> signal = wideSignal(5);
            for (std::size_t i = 0; i < after.size(); i++) after[i] = (short)(after[i] + signal[i]);
        }
        receive(after, isAnswered ? 130.0f : 10.0f, isAnswered ? 240.0f : 70.0f);
    }
    return result;
}

}

int main()
{
    executeTestCase("toneShowsAtItsFrequency", toneShowsAtItsFrequency);
    executeTestCase("tellsCloseTonesApart", tellsCloseTonesApart);
    executeTestCase("rowsFollowTime", rowsFollowTime);
    executeTestCase("noNewAudioGivesNoRows", noNewAudioGivesNoRows);
    executeTestCase("burstsMakeNoDifference", burstsMakeNoDifference);
    executeTestCase("clearingForgetsTheAudio", clearingForgetsTheAudio);
    executeTestCase("noiseIsThreeDbBelowTheOtherDisplays", noiseIsThreeDbBelowTheOtherDisplays);
    executeTestCase("oddSizesAreHarmless", oddSizesAreHarmless);
    executeTestCase("gapsAreNotWhite", gapsAreNotWhite);
    executeTestCase("completeSilenceKeepsTheLevels", completeSilenceKeepsTheLevels);
    executeTestCase("averagingMakesNoiseSmoother", averagingMakesNoiseSmoother);
    executeTestCase("transmittingChangesNoColours", transmittingChangesNoColours);
    return testResult();
}
