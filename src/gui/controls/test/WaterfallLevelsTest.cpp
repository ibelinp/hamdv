#include <cmath>
#include <iostream>
#include <limits>
#include <random>
#include <vector>

#include "../waterfall_levels.h"
#include "../../../test/UnitTestCommon.h"

namespace {

constexpr int NBINS = 512;
constexpr int FROM_BIN = 25;
constexpr int TO_BIN = 358;
constexpr float ROW_SECS = 0.1f;
constexpr int CONTRAST = WATERFALL_DEFAULT_CONTRAST;

std::vector<float> noise(float db)
{
    static std::mt19937 random(1);
    std::normal_distribution<float> spread(db, 1.5f);
    std::vector<float> row(NBINS);
    for (float& level : row) level = spread(random);
    return row;
}

void run(WaterfallLevels& levels, float noiseDb, int fromBin, int toBin, float signalDb, float secs)
{
    for (float t = 0; t < secs; t += ROW_SECS)
    {
        std::vector<float> row = noise(noiseDb);
        for (int i = fromBin; i < toBin; i++) row[i] = signalDb;
        levels.update(row.data(), FROM_BIN, TO_BIN, ROW_SECS);
    }
}

// What the old colouring got wrong: it only showed the 20 dB below the
// strongest signal.
bool weakSignalShowsBesideAStrongOne()
{
    WaterfallLevels levels;
    run(levels, -60, 100, 103, -10, 10);
    int weak = levels.intensity(-52, CONTRAST);
    int background = levels.intensity(-60, CONTRAST);
    return weak > background + 30;
}

// Quiet or loud audio looks the same.
bool volumeMakesNoDifference()
{
    WaterfallLevels quiet;
    WaterfallLevels loud;
    run(quiet, -80, 0, 0, 0, 10);
    run(loud, -20, 0, 0, 0, 10);
    return std::abs(quiet.intensity(-70, CONTRAST) - loud.intensity(-10, CONTRAST)) < 8;
}

// A signal nearly as wide as the band isn't taken for noise.
bool wideSignalStaysBright()
{
    WaterfallLevels levels;
    run(levels, -50, 0, 0, 0, 5);
    run(levels, -50, 45, 340, -25, 60);
    return levels.intensity(-25, CONTRAST) > 150;
}

bool followsNoiseQuickly()
{
    WaterfallLevels levels;
    run(levels, -20, 0, 0, 0, 5);
    run(levels, -50, 0, 0, 0, 6);
    bool down = std::abs(levels.noiseDb() + 51) < 2;
    run(levels, -20, 0, 0, 0, 6);
    return down && std::abs(levels.noiseDb() + 21) < 2;
}

// Beyond the edges of the radio's filter it's far quieter than the noise.
bool radioFilterDoesNotLowerTheNoise()
{
    WaterfallLevels levels;
    for (int row = 0; row < 100; row++)
    {
        std::vector<float> levelsDb = noise(-40);
        for (int i = FROM_BIN; i < FROM_BIN + 40; i++) levelsDb[i] = -90;
        levels.update(levelsDb.data(), FROM_BIN, TO_BIN, ROW_SECS);
    }
    return std::abs(levels.noiseDb() + 41) < 2;
}

bool narrowerFilterChangesNothing()
{
    WaterfallLevels levels;
    run(levels, -40, 0, 0, 0, 10);
    run(levels, -40, FROM_BIN, FROM_BIN + 40, -90, 10);
    return std::abs(levels.noiseDb() + 41) < 3;
}

// Another station answers as soon as we stop transmitting.
bool wideSignalIsBrightRightAfterTransmitting()
{
    WaterfallLevels levels;
    run(levels, -50, 0, 0, 0, 10);
    levels.restart();
    run(levels, -50, 45, 340, -25, 10);
    return levels.intensity(-25, CONTRAST) > 150;
}

bool silenceIsForgotten()
{
    WaterfallLevels levels;
    run(levels, -500, 0, 0, 0, 10);
    run(levels, -40, 0, 0, 0, 1);
    return std::abs(levels.noiseDb() + 41) < 2;
}

// The radio's noise, between the edges of its filter.
int noiseIntensityAfter(float noiseBeforeDb, float noiseDb, int contrast, float secs)
{
    WaterfallLevels levels;
    run(levels, noiseBeforeDb, 0, 0, 0, 10);
    run(levels, noiseBeforeDb, FROM_BIN + 25, TO_BIN - 25, noiseDb, secs);
    return levels.intensity(noiseDb, contrast);
}

// Started before the radio was turned on, or with its level all the way down.
bool audioThatStartsLateIsNotAllWhite()
{
    bool result = true;
    for (int contrast : { 0, 50, 100 }) result &= noiseIntensityAfter(-85, -30, contrast, 5) < 80;
    return result;
}

// Turned up from a level that could be noise. It can't be told from a signal
// as wide as the band, but still has to leave room for anything stronger.
bool louderNoiseIsNotAllWhite()
{
    bool result = true;
    for (int contrast : { 0, 50, 100 }) result &= noiseIntensityAfter(-55, -10, contrast, 1) < 180;
    return result;
}

// The radio's noise with its filter set narrow, e.g. for an 800 Hz mode, so
// that most of the band is beyond its edges.
bool noiseInANarrowFilterIsNotWhite()
{
    bool result = true;
    for (float beyondDb : { -75.0f, -90.0f, -190.0f })
    {
        for (int contrast : { 0, 50, 100 })
        {
            WaterfallLevels levels;
            run(levels, beyondDb, 140, 240, -40, 10);
            int noiseIntensity = levels.intensity(-40, contrast);
            result &= noiseIntensity > 0 && noiseIntensity < 120;
            result &= levels.intensity(-25, contrast) > noiseIntensity + 50; // a signal stands out
        }
    }
    return result;
}

bool strongWideSignalIsNotWhite()
{
    WaterfallLevels levels;
    run(levels, -60, 140, 240, -10, 10);
    int intensity = levels.intensity(-10, CONTRAST);
    return intensity > 180 && intensity < 250;
}

bool startsAfreshAfterTransmitting()
{
    WaterfallLevels levels;
    run(levels, -70, 0, 0, 0, 10);
    levels.restart();
    run(levels, -30, 0, 0, 0, 1);
    return levels.noiseDb() > -35;
}

// With "Auto level" off, the darkest colour's level is held: that looks the
// same at first, and then stays whatever the noise does.
bool heldLevelLooksTheSame()
{
    WaterfallLevels levels;
    float range = waterfallRangeDb(CONTRAST);
    bool result = !levels.hasLevels() && !levels.hasLearned();
    run(levels, -60, 0, 0, 0, 1);
    result &= levels.hasLevels() && !levels.hasLearned();
    run(levels, -60, 0, 0, 0, 9);
    result &= levels.hasLearned();
    float heldDb = levels.darkestDb(range);
    for (float db = -80; db < 0; db += 1)
    {
        result &= waterfallIntensity(db, heldDb, range) == levels.intensity(db, CONTRAST);
    }
    int before = waterfallIntensity(-50, heldDb, range);
    run(levels, -40, 0, 0, 0, 10);
    result &= levels.intensity(-50, CONTRAST) < before && waterfallIntensity(-50, heldDb, range) == before;
    result &= waterfallIntensity(-50, heldDb - 5, range) > before; // "Level" further right
    result &= waterfallIntensity(-50, heldDb, range / 2) > before;    // "Range" further left
    return result;
}

bool moreContrastIsBrighter()
{
    WaterfallLevels levels;
    run(levels, -60, 0, 0, 0, 5);
    return levels.intensity(-50, 100) > levels.intensity(-50, 50) && levels.intensity(-50, 50) > levels.intensity(-50, 0);
}

bool oddInputStaysInRange()
{
    WaterfallLevels levels;
    std::vector<float> row(NBINS, -std::numeric_limits<float>::infinity());
    levels.update(row.data(), FROM_BIN, TO_BIN, ROW_SECS);
    levels.update(row.data(), 5, 5, ROW_SECS);
    for (float db : { -std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN(), -1e30f, 1e30f })
    {
        for (int contrast : { -50, 0, 100, 500 })
        {
            int intensity = levels.intensity(db, contrast);
            if (intensity < 0 || intensity > 255) return false;
        }
    }
    return true;
}

}

int main()
{
    executeTestCase("weakSignalShowsBesideAStrongOne", weakSignalShowsBesideAStrongOne);
    executeTestCase("volumeMakesNoDifference", volumeMakesNoDifference);
    executeTestCase("wideSignalStaysBright", wideSignalStaysBright);
    executeTestCase("followsNoiseQuickly", followsNoiseQuickly);
    executeTestCase("radioFilterDoesNotLowerTheNoise", radioFilterDoesNotLowerTheNoise);
    executeTestCase("narrowerFilterChangesNothing", narrowerFilterChangesNothing);
    executeTestCase("wideSignalIsBrightRightAfterTransmitting", wideSignalIsBrightRightAfterTransmitting);
    executeTestCase("silenceIsForgotten", silenceIsForgotten);
    executeTestCase("audioThatStartsLateIsNotAllWhite", audioThatStartsLateIsNotAllWhite);
    executeTestCase("louderNoiseIsNotAllWhite", louderNoiseIsNotAllWhite);
    executeTestCase("noiseInANarrowFilterIsNotWhite", noiseInANarrowFilterIsNotWhite);
    executeTestCase("strongWideSignalIsNotWhite", strongWideSignalIsNotWhite);
    executeTestCase("startsAfreshAfterTransmitting", startsAfreshAfterTransmitting);
    executeTestCase("heldLevelLooksTheSame", heldLevelLooksTheSame);
    executeTestCase("moreContrastIsBrighter", moreContrastIsBrighter);
    executeTestCase("oddInputStaysInRange", oddInputStaysInRange);
    return testResult();
}
