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
#include <array>
#include <cstddef>

#include <wx/colour.h>

// Red for the weakest, over amber, to green from where it's good on, and a
// brighter green for the strongest.
inline wxColour snrColour(float snrDb)
{
    struct Stop { float snrDb; int red, green, blue; };
    constexpr std::array<Stop, 4> STOPS = {{
        { -15, 0xe0, 0x4f, 0x3f }, { -6, 0xe8, 0xb0, 0x3a }, { 3, 0x4c, 0xd1, 0x72 }, { 30, 0x7d, 0xf5, 0x9f } }};

    std::size_t next = 1;
    while (next + 1 < STOPS.size() && snrDb > STOPS[next].snrDb) next++;
    Stop const& from = STOPS[next - 1];
    Stop const& to = STOPS[next];
    float amount = std::clamp((snrDb - from.snrDb) / (to.snrDb - from.snrDb), 0.0f, 1.0f);
    auto mix = [amount](int a, int b) { return (unsigned char)(a + (b - a) * amount); };
    return wxColour(mix(from.red, to.red), mix(from.green, to.green), mix(from.blue, to.blue));
}

#endif // SNR_COLORS_H
