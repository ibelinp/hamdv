//==========================================================================
// Name:            FrequencyBack.h
// Purpose:         The frequency to go back to after looking at another one.
// Created:         January 1, 2027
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
//==========================================================================

#ifndef FREQUENCY_BACK_H
#define FREQUENCY_BACK_H

#include <chrono>
#include <cstdint>

// Remembers the frequency the radio was left on before the one it's on now.
// Only one it stayed on for a while counts: not those it passed while being
// tuned, nor those a half-typed frequency reads as.
class FrequencyBack
{
public:
    using Clock = std::chrono::steady_clock;

    static constexpr std::chrono::seconds STAY{5};
    static constexpr uint64_t SAME_SPOT_HZ = 1000;

    // Whenever the frequency may have changed. hz: 0 if there's none.
    void update(uint64_t hz, Clock::time_point now)
    {
        // (The one until now may have been stayed on since the last call.)
        if (current_ != 0 && now - since_ >= STAY) settle_();
        if (hz != 0 && hz != current_)
        {
            current_ = hz;
            since_ = now;
        }
    }

    // Where goBack() would go, 0 if nowhere.
    uint64_t target() const
    {
        uint64_t hz = isSameSpot_(current_, settled_) ? previous_ : settled_;
        return isSameSpot_(current_, hz) ? 0 : hz;
    }

    // Going back again returns to where this was called.
    uint64_t goBack(Clock::time_point now)
    {
        uint64_t hz = target();
        if (hz != 0)
        {
            previous_ = current_;
            settled_ = current_ = hz;
            since_ = now;
        }
        return hz;
    }

private:
    uint64_t current_ = 0;
    Clock::time_point since_{};
    uint64_t settled_ = 0;  // the last one stayed on
    uint64_t previous_ = 0; // the one before that

    static bool isSameSpot_(uint64_t a, uint64_t b)
    {
        return (a > b ? a - b : b - a) < SAME_SPOT_HZ;
    }

    void settle_()
    {
        if (!isSameSpot_(current_, settled_)) previous_ = settled_;
        settled_ = current_;
    }
};

#endif // FREQUENCY_BACK_H
