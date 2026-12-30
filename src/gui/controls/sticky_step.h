//==========================================================================
// Name:            sticky_step.h
// Purpose:         Puts a changing number into words (e.g. weak, good or
//                  strong) without flickering between them.
//
// License:
//
//  This program is free software; you can redistribute it and/or modify
//  it under the terms of the GNU Lesser General Public License version 2.1,
//  as published by the Free Software Foundation.  This program is
//  distributed in the hope that it will be useful, but WITHOUT ANY
//  WARRANTY; without even the implied warranty of MERCHANTABILITY or
//  FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public
//  License for more details.
//
//  You should have received a copy of the GNU Lesser General Public License
//  along with this program; if not, see <http://www.gnu.org/licenses/>.
//
//==========================================================================

#ifndef STICKY_STEP_H
#define STICKY_STEP_H

#include <algorithm>

// Which of three steps a value is on: 0 below the lower limit, 2 from the
// upper one up, and 1 in between. It has to go below a limit by the margin to
// go back down a step.
class StickyStep
{
public:
    static constexpr int NONE = -1;

    // fallPerSec: how fast the value looked at falls, at most (0: at once).
    // For levels of speech, which has pauses.
    constexpr StickyStep(float lower, float upper, float margin, float fallPerSec = 0)
        : limits_{ lower, upper }, margin_(margin), fallPerSec_(fallPerSec)
    {
    }

    int update(float value, float secs = 0)
    {
        if (step_ == NONE)
        {
            held_ = value;
            step_ = 0;
        }
        held_ = fallPerSec_ > 0 ? std::max(value, held_ - fallPerSec_ * secs) : value;
        while (step_ < 2 && held_ >= limits_[step_]) step_++;
        while (step_ > 0 && held_ < limits_[step_ - 1] - margin_) step_--;
        return step_;
    }

    void reset() { step_ = NONE; }

private:
    float limits_[2];
    float margin_;
    float fallPerSec_;
    float held_ = 0;
    int step_ = NONE;
};

#endif // STICKY_STEP_H
