//=========================================================================
// Name:            waterfall_pacer.h
// Purpose:         Decides how many rows the waterfall moves by at a time.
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

#ifndef WATERFALL_PACER_H
#define WATERFALL_PACER_H

#include <algorithm>

// Audio arrives in bursts, and by the sound device's clock rather than the
// computer's. This shows it at an even speed all the same: it lets just enough
// audio wait to last from one burst to the next, going a little slower or
// faster to get there.
class WaterfallPacer
{
public:
    // How many rows to add now, secs after the last call, with audio for
    // numReady of them waiting.
    int advance(float secs, int numReady, float rowsPerSec)
    {
        due_ += secs * rowsPerSec * speed_;
        int rows = std::min((int)due_, std::max(numReady, 0));
        ranOut_ |= rows < (int)due_;
        due_ = std::min(due_ - (float)rows, 1.0f); // (no jump to catch up)

        leastSpareSecs_ = std::min(leastSpareSecs_, (float)(numReady - rows) / rowsPerSec);
        checkSecs_ += secs;
        if (checkSecs_ >= CHECK_SECS)
        {
            speed_ = ranOut_ ? SLOWEST : std::clamp(1.0f + (leastSpareSecs_ - SPARE_SECS) * 0.5f, SLOWEST, FASTEST);
            checkSecs_ = 0;
            leastSpareSecs_ = MOST_SPARE_SECS;
            ranOut_ = false;
        }
        return rows;
    }

    // The same for blank rows, which need no audio.
    int advanceBlank(float secs, float rowsPerSec)
    {
        due_ += secs * rowsPerSec;
        int rows = (int)due_;
        due_ -= (float)rows;
        return rows;
    }

private:
    static constexpr float CHECK_SECS = 1.0f;
    static constexpr float SPARE_SECS = 0.05f;
    static constexpr float MOST_SPARE_SECS = 10.0f;
    static constexpr float SLOWEST = 0.9f;
    static constexpr float FASTEST = 1.25f;

    float due_ = 0.0f; // rows
    float speed_ = 1.0f;
    float checkSecs_ = 0.0f;
    float leastSpareSecs_ = MOST_SPARE_SECS;
    bool ranOut_ = false;
};

#endif // WATERFALL_PACER_H
