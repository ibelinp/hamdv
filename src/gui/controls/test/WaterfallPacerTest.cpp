#include <algorithm>

#include "../waterfall_pacer.h"
#include "../../../test/UnitTestCommon.h"

namespace {

constexpr float ROWS_PER_SEC = 30.0f;
constexpr float TICK_SECS = 0.031f;

struct Result
{
    int rows = 0;       // in all
    int mostRows = 0;   // at a time
    int longestGap = 0; // in ticks without any rows
    float waiting = 0;  // seconds of audio, at the end
};

// Shows audio that comes in every burstSecs, by a clock running at
// clockSpeed. Looks at the last 20 seconds only, once it has settled.
Result run(float burstSecs, float clockSpeed = 1.0f, float backlogSecs = 0.0f)
{
    WaterfallPacer pacer;
    Result result;
    float arrived = backlogSecs, sinceBurst = 0;
    int shown = 0, gap = 0;
    for (float now = 0; now < 50.0f; now += TICK_SECS)
    {
        for (sinceBurst += TICK_SECS * clockSpeed; sinceBurst >= burstSecs; sinceBurst -= burstSecs) arrived += burstSecs;
        int ready = (int)(arrived * ROWS_PER_SEC) - shown;
        int rows = pacer.advance(TICK_SECS, ready, ROWS_PER_SEC);
        shown += rows;
        result.waiting = arrived - (float)shown / ROWS_PER_SEC;
        if (now < 30.0f) continue;
        result.rows += rows;
        result.mostRows = std::max(result.mostRows, rows);
        gap = rows > 0 ? 0 : gap + 1;
        result.longestGap = std::max(result.longestGap, gap);
    }
    return result;
}

bool isSmooth(Result const& result, float burstSecs)
{
    return result.mostRows <= 2 && result.longestGap <= 1 && result.waiting < burstSecs + 0.25f;
}

bool burstsAreEvenedOut()
{
    bool result = true;
    for (float burstSecs : { 0.02f, 0.1f, 0.12f, 0.25f, 0.4f })
    {
        Result shown = run(burstSecs);
        result &= isSmooth(shown, burstSecs) && shown.rows >= 585 && shown.rows <= 615;
    }
    return result;
}

bool followsTheSoundDevicesClock()
{
    return isSmooth(run(0.1f, 0.99f), 0.1f) && isSmooth(run(0.1f, 1.01f), 0.1f);
}

bool catchesUp()
{
    return isSmooth(run(0.1f, 1.0f, 1.0f), 0.1f);
}

bool stopsWithoutAudio()
{
    WaterfallPacer pacer;
    int rows = 0;
    for (int tick = 0; tick < 100; tick++) rows += pacer.advance(TICK_SECS, 0, ROWS_PER_SEC);
    // ...and doesn't jump when it's back.
    return rows == 0 && pacer.advance(TICK_SECS, 30, ROWS_PER_SEC) <= 2;
}

bool blankRowsNeedNoAudio()
{
    WaterfallPacer pacer;
    int rows = 0;
    for (int tick = 0; tick < 1000; tick++) rows += pacer.advanceBlank(TICK_SECS, ROWS_PER_SEC);
    return rows >= 929 && rows <= 930;
}

}

int main()
{
    executeTestCase("burstsAreEvenedOut", burstsAreEvenedOut);
    executeTestCase("followsTheSoundDevicesClock", followsTheSoundDevicesClock);
    executeTestCase("catchesUp", catchesUp);
    executeTestCase("stopsWithoutAudio", stopsWithoutAudio);
    executeTestCase("blankRowsNeedNoAudio", blankRowsNeedNoAudio);
    return testResult();
}
