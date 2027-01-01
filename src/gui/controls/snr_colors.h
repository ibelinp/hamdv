//==========================================================================
// Name:            snr_colors.h
// Purpose:         The colours that stand for an SNR.
// Created:         December 31, 2026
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
#ifndef SNR_COLORS_H
#define SNR_COLORS_H

#include <algorithm>
#include <cstddef>

#include <wx/colour.h>

#include "waterfall_colors.h"

// The waterfall's colours, for an SNR from -15 to +30 dB. (Not its darkest
// ones, which wouldn't show.)
inline wxColour snrColour(WaterfallColors const& colors, float snrDb)
{
    constexpr float LOWEST_DB = -15;
    constexpr float HIGHEST_DB = 30;
    constexpr float FIRST = 80;
    constexpr float LAST = 255;

    float amount = std::clamp((snrDb - LOWEST_DB) / (HIGHEST_DB - LOWEST_DB), 0.0f, 1.0f);
    auto const& color = colors[(std::size_t)(FIRST + amount * (LAST - FIRST))];
    return wxColour(color[0], color[1], color[2]);
}

#endif // SNR_COLORS_H
