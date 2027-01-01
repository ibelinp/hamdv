#include <chrono>
#include "../FrequencyBack.h"
#include "../../../test/UnitTestCommon.h"

namespace {

using namespace std::chrono_literals;

constexpr uint64_t A = 14236000;
constexpr uint64_t B = 7177000;
constexpr uint64_t C = 21313000;

struct Fixture
{
    FrequencyBack back;
    FrequencyBack::Clock::time_point now = FrequencyBack::Clock::now();

    void tune(uint64_t hz, std::chrono::milliseconds stay)
    {
        back.update(hz, now);
        now += stay;
    }
};

bool nowhereAtFirst()
{
    Fixture f;
    bool ok = f.back.target() == 0 && f.back.goBack(f.now) == 0;
    f.tune(0, 10s);
    f.tune(A, 10s);
    f.back.update(A, f.now);
    return ok && f.back.target() == 0;
}

bool returnsAndReturnsAgain()
{
    Fixture f;
    f.tune(A, 10s);
    f.tune(B, 1s);
    bool ok = f.back.target() == A;
    ok &= f.back.goBack(f.now) == A && f.back.target() == B;
    ok &= f.back.goBack(f.now) == B && f.back.target() == A;
    return ok;
}

bool skipsWhatWasPassed()
{
    Fixture f;
    f.tune(A, 10s);
    for (uint64_t hz = A + 100; hz < A + 20000; hz += 100) f.tune(hz, 50ms);
    bool ok = f.back.target() == A;
    f.tune(C, 10s);
    f.back.update(C, f.now);
    ok &= f.back.target() == A;
    f.tune(B, 10s);
    f.back.update(B, f.now);
    return ok && f.back.target() == C;
}

bool smallStepsAreTheSameSpot()
{
    Fixture f;
    f.tune(B, 10s);
    f.tune(A, 10s);
    f.tune(A + 300, 10s);
    f.back.update(A + 300, f.now);
    bool ok = f.back.target() == B;
    f.tune(C, 0s);
    return ok && f.back.target() == A + 300;
}

bool noFrequencyChangesNothing()
{
    Fixture f;
    f.tune(A, 10s);
    f.tune(0, 10s);
    f.tune(B, 0s);
    return f.back.target() == A;
}

}

int main()
{
    executeTestCase("nowhereAtFirst", nowhereAtFirst);
    executeTestCase("returnsAndReturnsAgain", returnsAndReturnsAgain);
    executeTestCase("skipsWhatWasPassed", skipsWhatWasPassed);
    executeTestCase("smallStepsAreTheSameSpot", smallStepsAreTheSameSpot);
    executeTestCase("noFrequencyChangesNothing", noFrequencyChangesNothing);
    return 0;
}
