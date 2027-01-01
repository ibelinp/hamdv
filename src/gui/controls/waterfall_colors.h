//=========================================================================
// Name:            waterfall_colors.h
// Purpose:         The colour schemes that the waterfall can be shown in.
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

#ifndef WATERFALL_COLORS_H
#define WATERFALL_COLORS_H

#include <array>

// Red, green and blue for each intensity from 0 to 255.
using WaterfallColors = std::array<std::array<unsigned char, 3>, 256>;

// Schemes are known by their number in the settings file, so new ones go at
// the end.
constexpr int WATERFALL_DEFAULT_SCHEME = 32; // Thermal

int waterfallSchemeCount();

// The default scheme if there's no such one.
int validWaterfallScheme(int scheme);

const char* waterfallSchemeName(int scheme);

WaterfallColors waterfallColors(int scheme);

#endif // WATERFALL_COLORS_H
