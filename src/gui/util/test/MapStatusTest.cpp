#include <chrono>
#include <optional>
#include "../MapStatus.h"
#include "../../../test/UnitTestCommon.h"

namespace {

using Kind = MapStatus::Kind;
using namespace std::chrono_literals;

struct Fixture
{
    MapStatus status;
    MapStatus::Clock::time_point now = MapStatus::Clock::now();
    MapStatus::Station station{ "NORAV2", 14236000, false, true };

    std::optional<Kind> after(std::chrono::milliseconds time)
    {
        now += time;
        return status.update(now, station);
    }

    bool say(Kind kind)
    {
        after(0ms);
        while (status.kind() != kind) status.click(now);
        return after(1500ms) == kind;
    }

    bool isOver() { return after(0ms) == Kind::TRX && status.kind() == Kind::TRX; }
};

bool sendsOnlyWhatItSettlesOn()
{
    Fixture f;
    bool ok = !f.after(0ms) && f.status.kind() == Kind::TRX;
    f.status.click(f.now);
    ok &= f.status.kind() == Kind::CQ && f.status.minutesLeft(f.now) == 10 && !f.after(1400ms);
    f.status.click(f.now);
    ok &= f.status.kind() == Kind::BK && f.status.minutesLeft(f.now) == 3 && !f.after(1400ms);
    f.status.click(f.now);
    ok &= f.status.kind() == Kind::RX && !f.after(1400ms) && f.after(100ms) == Kind::RX && !f.after(5000ms);
    // All the way round: nothing's changed.
    for (int i = 0; i < 4; i++) f.status.click(f.now);
    return ok && !f.after(2000ms) && f.status.kind() == Kind::RX;
}

bool cqLastsTenMinutes()
{
    Fixture f;
    bool ok = f.say(Kind::CQ) && f.status.minutesLeft(f.now) == 10;
    ok &= !f.after(2min + 1s) && f.status.minutesLeft(f.now) == 8;
    // Past it and back isn't a new one.
    for (int i = 0; i < 4; i++) f.status.click(f.now);
    ok &= !f.after(2000ms) && f.status.minutesLeft(f.now) == 8;
    ok &= !f.after(7min + 56s) && f.status.minutesLeft(f.now) == 1;
    return ok && f.after(1s) == Kind::TRX && f.status.kind() == Kind::TRX;
}

bool cqEndsElsewhere()
{
    Fixture f;
    bool ok = f.say(Kind::CQ);
    f.station.frequencyHz += 1000;
    ok &= !f.after(0ms);
    f.station.frequencyHz += 1;
    ok &= f.isOver() && f.say(Kind::CQ);
    f.station.mode = "RADEV2";
    ok &= f.isOver() && f.say(Kind::CQ);
    f.station.isTransmitting = true; // (that's how to call CQ)
    ok &= !f.after(0ms);
    f.station.isConnected = false;
    return ok && f.isOver();
}

bool cqNotSentYetIsForgotten()
{
    Fixture f;
    f.after(0ms);
    f.status.click(f.now);
    f.station.mode = "PACEV1";
    return !f.after(100ms) && f.status.kind() == Kind::TRX && !f.after(3000ms);
}

bool bkLastsThreeMinutes()
{
    Fixture f;
    bool ok = f.say(Kind::CQ);
    f.after(5min);
    ok &= f.say(Kind::BK) && f.status.minutesLeft(f.now) == 3;
    ok &= !f.after(2min + 59s) && f.status.minutesLeft(f.now) == 1;
    return ok && f.after(1s) == Kind::TRX && f.status.kind() == Kind::TRX;
}

bool bkEndsElsewhereOrWhenTransmitting()
{
    Fixture f;
    bool ok = f.say(Kind::BK);
    f.station.frequencyHz -= 1001;
    ok &= f.isOver() && f.say(Kind::BK);
    f.station.mode = "RADEV2";
    ok &= f.isOver() && f.say(Kind::BK);
    f.station.isConnected = false;
    ok &= f.isOver();
    f.station.isConnected = true;
    ok &= f.say(Kind::BK);
    f.station.isTransmitting = true;
    ok &= f.isOver();
    // Nor can it be chosen meanwhile.
    f.status.click(f.now);
    f.status.click(f.now);
    ok &= f.status.kind() == Kind::RX;
    // One that isn't sent yet.
    f.station.isTransmitting = false;
    f.after(3000ms);
    while (f.status.kind() != Kind::BK) f.status.click(f.now);
    f.station.isTransmitting = true;
    f.after(100ms);
    return ok && f.status.kind() == Kind::TRX;
}

bool rxEndsWhenTransmitting()
{
    Fixture f;
    bool ok = f.say(Kind::RX);
    f.station.mode = "RADEV2";
    f.station.frequencyHz = 7177000;
    ok &= !f.after(60min) && f.status.kind() == Kind::RX;
    f.station.isTransmitting = true;
    return ok && f.isOver();
}

} // namespace

int main()
{
    executeTestCase("sendsOnlyWhatItSettlesOn", sendsOnlyWhatItSettlesOn);
    executeTestCase("cqLastsTenMinutes", cqLastsTenMinutes);
    executeTestCase("cqEndsElsewhere", cqEndsElsewhere);
    executeTestCase("cqNotSentYetIsForgotten", cqNotSentYetIsForgotten);
    executeTestCase("bkLastsThreeMinutes", bkLastsThreeMinutes);
    executeTestCase("bkEndsElsewhereOrWhenTransmitting", bkEndsElsewhereOrWhenTransmitting);
    executeTestCase("rxEndsWhenTransmitting", rxEndsWhenTransmitting);
    return 0;
}
