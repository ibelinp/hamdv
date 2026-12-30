#include <vector>

#include "../spectrum_scale.h"
#include "../../../test/UnitTestCommon.h"

namespace {

constexpr int NBINS = 384;
constexpr int FROM_BIN = 25;
constexpr int TO_BIN = 358;
constexpr float DT = 0.1f;

std::vector<float> spectrum(float noiseDb, float signalDb = -999)
{
    std::vector<float> row(NBINS);
    for (int i = 0; i < NBINS; i++)
    {
        row[i] = noiseDb + (float)(i % 5) - 2.0f;
        if (i > 150 && i < 200) row[i] = std::max(row[i], signalDb);
    }
    return row;
}

void run(SpectrumScale& scale, std::vector<float> const& row, float secs, int range = 40)
{
    for (float t = 0; t < secs; t += DT) scale.update(row.data(), FROM_BIN, TO_BIN, DT, range);
}

// Whatever the radio's level, the noise is in the lowest third.
bool noiseIsNearTheBottom()
{
    bool result = true;
    for (float noise : { -90.0f, -50.0f, -25.0f, -5.0f, 10.0f })
    {
        SpectrumScale scale;
        run(scale, spectrum(noise), 10);
        float aboveBottom = noise - (scale.topDb() - 40);
        result &= aboveBottom > 2 && aboveBottom < 16;
    }
    return result;
}

bool strongSignalFits()
{
    SpectrumScale scale;
    run(scale, spectrum(-40), 5);
    run(scale, spectrum(-40, 5), 1);
    return scale.topDb() >= 5;
}

bool comesBackAfterAStrongSignal()
{
    SpectrumScale scale;
    run(scale, spectrum(-40), 5);
    float before = scale.topDb();
    run(scale, spectrum(-40, 5), 5);
    run(scale, spectrum(-40), 30);
    return std::fabs(scale.topDb() - before) <= 5;
}

// The noise's own ups and downs don't move it.
bool steadyNoiseKeepsItStill()
{
    SpectrumScale scale;
    run(scale, spectrum(-30), 5);
    float before = scale.topDb();
    for (int i = 0; i < 100; i++)
    {
        run(scale, spectrum(-30 + (float)(i % 3) - 1), DT);
        if (scale.topDb() != before) return false;
    }
    return true;
}

bool silenceChangesNothing()
{
    SpectrumScale scale;
    run(scale, spectrum(-30), 5);
    float before = scale.topDb();
    std::vector<float> silence(NBINS, -300.0f);
    run(scale, silence, 5);
    scale.update(silence.data(), 10, 10, DT, 40);
    return scale.topDb() == before;
}

bool widerRangeShowsMoreAbove()
{
    SpectrumScale scale;
    run(scale, spectrum(-30), 5, 40);
    float before = scale.topDb();
    run(scale, spectrum(-30), DT, 70);
    return scale.topDb() >= before + 25;
}

// Turning "Auto level" off goes on from what it showed.
bool shiftShowsTheSame()
{
    SpectrumScale scale;
    bool result = scale.shiftDbOr(7) == 7; // (no audio yet)
    run(scale, spectrum(-50), 10);
    result &= -(float)scale.shiftDbOr(7) == scale.topDb();
    SpectrumScale quiet;
    run(quiet, spectrum(-150), 10);
    result &= quiet.shiftDbOr(7) == SPECTRUM_MAX_SHIFT;
    return result;
}

// Turning "Auto level" off keeps the waterfall's level as well, but signals off
// the bottom of the spectrum are never bright in it, whatever it was before.
bool waterfallStaysWithTheSpectrum()
{
    bool result = spectrumBottomDb(5, 40) == -45;
    result &= waterfallAboveBottomDb(-38, 5, 40) == 7;
    result &= waterfallAboveBottomDb(-38, -30, 20) == WATERFALL_MIN_ABOVE_BOTTOM;
    result &= waterfallAboveBottomDb(0, 50, 80) == WATERFALL_MAX_ABOVE_BOTTOM;
    result &= waterfallAboveBottomDb(NAN, 5, 40) == WATERFALL_DEFAULT_ABOVE_BOTTOM;
    return result;
}

bool averagesTheLatest()
{
    SpectrumAverage average;
    std::vector<float> levels;
    bool result = true;
    for (int n = 1; n <= 20; n++)
    {
        float bins[] = { (float)n, -(float)n };
        average.add(bins, 2, 4, levels);
        // (There are fewer to begin with.)
        float expected = n >= 4 ? (float)n - 1.5f : (float)(n + 1) / 2;
        result &= levels.size() == 2 && std::fabs(levels[0] - expected) < 0.001f && std::fabs(levels[1] + expected) < 0.001f;
    }
    // A change of how many shows right away.
    float bins[] = { 21, -21 };
    average.add(bins, 2, 8, levels);
    result &= std::fabs(levels[0] - 17.5f) < 0.001f;
    average.add(bins, 2, 1, levels);
    return result && levels[0] == 21;
}

}

int main()
{
    executeTestCase("noiseIsNearTheBottom", noiseIsNearTheBottom);
    executeTestCase("strongSignalFits", strongSignalFits);
    executeTestCase("comesBackAfterAStrongSignal", comesBackAfterAStrongSignal);
    executeTestCase("steadyNoiseKeepsItStill", steadyNoiseKeepsItStill);
    executeTestCase("silenceChangesNothing", silenceChangesNothing);
    executeTestCase("widerRangeShowsMoreAbove", widerRangeShowsMoreAbove);
    executeTestCase("shiftShowsTheSame", shiftShowsTheSame);
    executeTestCase("waterfallStaysWithTheSpectrum", waterfallStaysWithTheSpectrum);
    executeTestCase("averagesTheLatest", averagesTheLatest);
    return testResult();
}
