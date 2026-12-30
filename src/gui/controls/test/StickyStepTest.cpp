#include <utility>

#include "../sticky_step.h"
#include "../../../test/UnitTestCommon.h"

namespace {

bool goesByTheLimits()
{
    bool result = true;
    for (auto [value, expected] : { std::pair{ -5.0f, 0 }, { 2.9f, 0 }, { 3.0f, 1 }, { 14.9f, 1 }, { 15.0f, 2 }, { 40.0f, 2 } })
    {
        StickyStep step(3, 15, 1);
        result &= step.update(value) == expected;
    }
    return result;
}

bool staysPutNearALimit()
{
    StickyStep step(3, 15, 1);
    bool result = step.update(3.1f) == 1;
    result &= step.update(2.5f) == 1;
    result &= step.update(1.9f) == 0;
    result &= step.update(2.9f) == 0;
    result &= step.update(20.0f) == 2; // two at once
    result &= step.update(-20.0f) == 0;
    return result;
}

bool startsOverOnceReset()
{
    StickyStep step(3, 15, 1);
    step.update(5.0f);
    step.reset();
    return step.update(2.5f) == 0;
}

bool pausesAreBridged()
{
    StickyStep step(-27, -3, 3, 3);
    bool result = step.update(-15.0f, 0.1f) == 1;
    for (int tick = 0; tick < 40; tick++) result &= step.update(-60.0f, 0.1f) == 1; // 4 s
    for (int tick = 0; tick < 20; tick++) step.update(-60.0f, 0.1f);
    result &= step.update(-60.0f, 0.1f) == 0;
    result &= step.update(-1.0f, 0.1f) == 2; // but louder is at once
    return result;
}

} // namespace

int main()
{
    executeTestCase("goesByTheLimits", goesByTheLimits);
    executeTestCase("staysPutNearALimit", staysPutNearALimit);
    executeTestCase("startsOverOnceReset", startsOverOnceReset);
    executeTestCase("pausesAreBridged", pausesAreBridged);
    return testResult();
}
