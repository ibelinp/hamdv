//=========================================================================
// Name:            waterfall_colors.cpp
// Purpose:         The colour schemes that the waterfall can be shown in.
//
//                  From Viridis on, they're the colormaps of SpectraRemote
//                  (by Pieter Ibelings, N4IP). Among those, Viridis, Plasma,
//                  Inferno, Magma and Cividis follow matplotlib's, Mako
//                  follows seaborn's and Turbo Google's. Rainbow K, Magenta
//                  BMW, Embers K and Mono K are adapted (reversed, and
//                  reduced to fewer points) from Peter Kovesi's perceptually
//                  uniform colour maps, https://colorcet.com, CC BY 4.0.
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

#include "waterfall_colors.h"

#include <cmath>
#include <cstddef>
#include <vector>

namespace
{

// A colour (0xRRGGBB) at an intensity. Those between are blended.
struct Stop
{
    int intensity;
    unsigned color;
};

struct Scheme
{
    const char* name;
    std::vector<Stop> stops; // none for the ones that are calculated
};

const std::vector<Scheme>& schemes()
{
    static const std::vector<Scheme> SCHEMES = {
        { "Multicolor", {} },
        { "Black & White", { { 0, 0x000000 }, { 255, 0xFFFFFF } } },
        { "Blue Tint", { { 0, 0x000000 }, { 127, 0x7F7FFF }, { 255, 0xFFFFFF } } },
        { "Blue to Yellow", { { 0, 0x000008 }, { 51, 0x0A1A5C }, { 107, 0x125C8C }, { 158, 0x3CA07D }, { 209, 0xE8C83C }, { 255, 0xFFFACD } } },
        { "Viridis", {
            { 0, 0x450054 }, { 64, 0x4778A3 }, { 128, 0x21A885 }, { 191, 0x8ACC38 }, { 255, 0xFCE824 },
        } },
        { "Plasma", {
            { 0, 0x0D0887 }, { 64, 0x7D03A8 }, { 128, 0xCC3378 }, { 191, 0xF78C0A }, { 255, 0xF0FA21 },
        } },
        { "Inferno", {
            { 0, 0x000004 }, { 51, 0x1F0A3D }, { 102, 0x96291C }, { 153, 0xE06305 }, { 204, 0xFAD133 },
            { 255, 0xFCFFA3 },
        } },
        { "Magma", {
            { 0, 0x000004 }, { 51, 0x1F0A3D }, { 102, 0x781C6E }, { 153, 0xD14533 }, { 204, 0xFCAB1F },
            { 255, 0xFCFCBF },
        } },
        { "Cividis", {
            { 0, 0x00214C }, { 38, 0x213B69 }, { 76, 0x4C5C75 }, { 115, 0x787573 }, { 153, 0x9E8F66 },
            { 191, 0xC7AD4C }, { 230, 0xF0CF29 }, { 255, 0xFCE836 },
        } },
        { "Turbo", {
            { 0, 0x30123B }, { 18, 0x40248F }, { 38, 0x2B5CDE }, { 64, 0x1A99ED }, { 89, 0x29C9B5 },
            { 115, 0x5EE669 }, { 140, 0xA8F033 }, { 166, 0xE6D921 }, { 191, 0xFCAD1A }, { 217, 0xF56E1C },
            { 237, 0xD1301A }, { 255, 0x7A0303 },
        } },
        { "Mako", {
            { 0, 0x0A0512 }, { 38, 0x241245 }, { 76, 0x3B2B85 }, { 115, 0x335CA3 }, { 153, 0x248F9E },
            { 191, 0x45BA94 }, { 224, 0x9EDEB2 }, { 255, 0xD9F5DE },
        } },
        { "SpectraVue", {
            { 0, 0x000000 }, { 43, 0x0000FF }, { 87, 0x00FFFF }, { 120, 0x00FF00 }, { 154, 0xFFFF00 },
            { 217, 0xFF0000 }, { 255, 0xFF0080 },
        } },
        { "Fire", {
            { 0, 0x00001F }, { 61, 0x6600D9 }, { 89, 0x8C00BF }, { 120, 0xAB0080 }, { 140, 0xD90F26 },
            { 166, 0xF04C00 }, { 191, 0xFF8C00 }, { 217, 0xFFCC00 }, { 242, 0xFFFF5E }, { 255, 0xFFFFFF },
        } },
        { "GNU Radio", {
            { 0, 0x000014 }, { 26, 0x0000FA }, { 56, 0x4C66F5 }, { 82, 0x8CCCCC }, { 102, 0x0DC20D },
            { 128, 0xF5FA08 }, { 148, 0xFFBF00 }, { 173, 0xFF4000 }, { 194, 0xFF0300 }, { 217, 0xDE6B6B },
            { 237, 0xADADAD }, { 255, 0xF0F0F0 },
        } },
        { "Ion", {
            { 0, 0x000000 }, { 38, 0x000061 }, { 66, 0x004033 }, { 84, 0x008000 }, { 115, 0x738073 },
            { 140, 0xAD1AAB }, { 166, 0xE61C78 }, { 191, 0xFF573D }, { 217, 0xFFB53B }, { 242, 0xFFF075 },
            { 255, 0xFFF0A8 },
        } },
        { "LOFAR", {
            { 0, 0x000000 }, { 20, 0x00004C }, { 64, 0x0000FA }, { 89, 0x4000BF }, { 115, 0x990066 },
            { 128, 0xFA0000 }, { 148, 0xFF3300 }, { 171, 0xFF8000 }, { 199, 0xFFF500 }, { 224, 0xFFFF6E },
            { 255, 0xFFFFFF },
        } },
        { "N4IP", {
            { 0, 0x000000 }, { 13, 0x0000FC }, { 51, 0x0070D4 }, { 89, 0x00C287 }, { 115, 0x1AFF70 },
            { 140, 0x69FF4A }, { 161, 0xC9FF1A }, { 173, 0xFFF500 }, { 199, 0xFFA800 }, { 224, 0xFF4200 },
            { 237, 0xFF0000 }, { 255, 0x800000 },
        } },
        { "Space", {
            { 0, 0x000000 }, { 64, 0x4F4F4F }, { 128, 0xFFFFFF }, { 140, 0xFFADFF }, { 153, 0xFF80FF },
            { 166, 0xC40A14 }, { 178, 0xFF4000 }, { 194, 0xFFA600 }, { 209, 0xFFF500 }, { 222, 0x00C414 },
            { 232, 0x00FFFF }, { 242, 0x4080FF }, { 255, 0x40408A },
        } },
        { "Linrad", {
            { 0, 0x010103 }, { 8, 0x010119 }, { 16, 0x000032 }, { 24, 0x000048 }, { 32, 0x000055 },
            { 40, 0x000E62 }, { 48, 0x00266A }, { 56, 0x003A70 }, { 64, 0x014E72 }, { 72, 0x016070 },
            { 80, 0x017261 }, { 88, 0x007F51 }, { 96, 0x008C3D }, { 104, 0x009422 }, { 112, 0x0C9A05 },
            { 120, 0x439D01 }, { 128, 0x789D00 }, { 135, 0x8E9901 }, { 143, 0xA99001 }, { 151, 0xBB8401 },
            { 159, 0xC47501 }, { 167, 0xCC6401 }, { 175, 0xD15200 }, { 183, 0xDA3D01 }, { 191, 0xE42700 },
            { 199, 0xF31414 }, { 207, 0xFF3F3F }, { 215, 0xFF6161 }, { 223, 0xFF7D7D }, { 231, 0xFFA0A0 },
            { 239, 0xFFC7C7 }, { 247, 0xFFDDDD }, { 255, 0xFFFAFA },
        } },
        { "Green Phosphor", {
            { 0, 0x000000 }, { 38, 0x001400 }, { 89, 0x004C05 }, { 140, 0x00990D }, { 191, 0x0DD91A },
            { 230, 0x4CF24C }, { 255, 0xB2FFB2 },
        } },
        { "Amber Phosphor", {
            { 0, 0x000000 }, { 38, 0x290D00 }, { 89, 0x782900 }, { 140, 0xC76300 }, { 191, 0xFFB514 },
            { 230, 0xFFD966 }, { 255, 0xFFF0B2 },
        } },
        { "Blue Phosphor", {
            { 0, 0x000000 }, { 38, 0x000529 }, { 89, 0x0A1F82 }, { 140, 0x1F4FDB }, { 191, 0x63B5FF },
            { 230, 0xB2E0FF }, { 255, 0xDBF0FF },
        } },
        { "Hot", {
            { 0, 0x000000 }, { 84, 0xFF0000 }, { 168, 0xFFFF00 }, { 255, 0xFFFFFF },
        } },
        { "Cyan Hot", {
            { 0, 0x000000 }, { 51, 0x00333D }, { 102, 0x00C7DB }, { 128, 0xFFFFFF }, { 178, 0xFFDB33 },
            { 217, 0xFF4C1A }, { 255, 0xCC1A0D },
        } },
        { "Rainbow K", {
            { 0, 0x0035F9 }, { 8, 0x0049E1 }, { 16, 0x0059CA }, { 24, 0x0067B3 }, { 32, 0x00739D },
            { 40, 0x1C7C89 }, { 48, 0x318476 }, { 56, 0x3B8C63 }, { 64, 0x3F944E }, { 72, 0x3F9D35 },
            { 80, 0x42A51B }, { 88, 0x55AB0D }, { 96, 0x6AAF0F }, { 104, 0x7EB412 }, { 112, 0x91B915 },
            { 120, 0xA3BD18 }, { 128, 0xB5C11B }, { 135, 0xC4C51E }, { 143, 0xD6C921 }, { 151, 0xE7CC23 },
            { 159, 0xF5CD25 }, { 167, 0xFCC522 }, { 175, 0xFEBB1D }, { 183, 0xFFB018 }, { 191, 0xFFA413 },
            { 199, 0xFF990D }, { 207, 0xFF8D07 }, { 215, 0xFF8002 }, { 223, 0xFF7300 }, { 231, 0xFF6500 },
            { 239, 0xFF5500 }, { 247, 0xFF4300 }, { 255, 0xFF2A00 },
        } },
        { "Magenta BMW", {
            { 0, 0x000558 }, { 8, 0x00096B }, { 16, 0x000B7E }, { 24, 0x000D92 }, { 32, 0x0010A6 },
            { 40, 0x0013BA }, { 48, 0x0016CD }, { 56, 0x0019DE }, { 64, 0x001CEB }, { 72, 0x001EF4 },
            { 80, 0x001FFB }, { 88, 0x361FFF }, { 96, 0x5A1FFF }, { 104, 0x771FFF }, { 112, 0x8F1FFF },
            { 120, 0xA51EFF }, { 128, 0xB81EFF }, { 135, 0xC820FF }, { 143, 0xD728FF }, { 151, 0xE532FF },
            { 159, 0xEF3FFF }, { 167, 0xF84EFF }, { 175, 0xFD5EFF }, { 183, 0xFF70FF }, { 191, 0xFF81FF },
            { 199, 0xFF90FF }, { 207, 0xFF9EFF }, { 215, 0xFFACFF }, { 223, 0xFFB9FF }, { 231, 0xFFC6FF },
            { 239, 0xFFD2FF }, { 247, 0xFFDFFF }, { 255, 0xFEEBFE },
        } },
        { "Embers K", {
            { 0, 0x111111 }, { 8, 0x26120E }, { 16, 0x38100B }, { 24, 0x490C08 }, { 32, 0x590606 },
            { 40, 0x670204 }, { 48, 0x740203 }, { 56, 0x810202 }, { 64, 0x8D0302 }, { 72, 0x9A0403 },
            { 80, 0xA70603 }, { 88, 0xB50703 }, { 96, 0xC20A03 }, { 104, 0xCF0E03 }, { 112, 0xDC1604 },
            { 120, 0xE81E05 }, { 128, 0xF32B06 }, { 135, 0xFA3908 }, { 143, 0xFE4C0A }, { 151, 0xFF600D },
            { 159, 0xFF7110 }, { 167, 0xFE8113 }, { 175, 0xFD9015 }, { 183, 0xFB9F19 }, { 191, 0xF8AD1F },
            { 199, 0xF4BB27 }, { 207, 0xF1C837 }, { 215, 0xF3D354 }, { 223, 0xF6DC74 }, { 231, 0xFAE594 },
            { 239, 0xFDEEB7 }, { 247, 0xFFF6DA }, { 255, 0xFFFFFF },
        } },
        { "Mondrian", {
            { 0, 0x8C8C8C }, { 8, 0x838383 }, { 16, 0x7A7A7A }, { 24, 0x727272 }, { 32, 0x696969 },
            { 40, 0x606060 }, { 48, 0x575757 }, { 56, 0x4F4F4F }, { 64, 0x464646 }, { 72, 0x3A3939 },
            { 80, 0x2E2D2D }, { 88, 0x222121 }, { 96, 0x161515 }, { 104, 0x0B0909 }, { 112, 0x120305 },
            { 120, 0x270206 }, { 128, 0x3B0108 }, { 135, 0x4D0109 }, { 143, 0x62010C }, { 151, 0x790612 },
            { 159, 0x900A19 }, { 167, 0xA70E1F }, { 175, 0xBE1225 }, { 183, 0xCC1435 }, { 191, 0xD4144D },
            { 199, 0xDC1464 }, { 207, 0xE4147C }, { 215, 0xE91D97 }, { 223, 0xEE2AB3 }, { 231, 0xF336CF },
            { 239, 0xF75AE1 }, { 247, 0xFB91EB }, { 255, 0xFFC8F5 },
        } },
        { "Outdoor Alert", {
            { 0, 0xF5F5F5 }, { 8, 0xEBEBEB }, { 16, 0xE1E1E1 }, { 24, 0xD8D8D8 }, { 32, 0xCECECE },
            { 40, 0xC4C4C4 }, { 48, 0xBABABA }, { 56, 0xB1B1B1 }, { 64, 0xA7A7A7 }, { 72, 0x9E9E9E },
            { 80, 0x949494 }, { 88, 0x8A8A8A }, { 96, 0x808080 }, { 104, 0x777777 }, { 112, 0x6D6D6D },
            { 120, 0x646464 }, { 128, 0x5A5A5A }, { 135, 0x515151 }, { 143, 0x484848 }, { 151, 0x3E3E3E },
            { 159, 0x343434 }, { 167, 0x2A2A2A }, { 175, 0x212121 }, { 183, 0x171717 }, { 191, 0x460A0A },
            { 199, 0x871212 }, { 207, 0xC71B1B }, { 215, 0xEE4420 }, { 223, 0xFF6800 }, { 231, 0xFF8D00 },
            { 239, 0xFFAF0F }, { 247, 0xFFD470 }, { 255, 0xFFF9D2 },
        } },
        { "Mono K", {
            { 0, 0x000000 }, { 8, 0x0B0B0B }, { 16, 0x141414 }, { 24, 0x1A1A1A }, { 32, 0x212121 },
            { 40, 0x272727 }, { 48, 0x2E2E2E }, { 56, 0x353535 }, { 64, 0x3B3C3C }, { 72, 0x434343 },
            { 80, 0x4A4A4A }, { 88, 0x515151 }, { 96, 0x595959 }, { 104, 0x606060 }, { 112, 0x686868 },
            { 120, 0x707070 }, { 128, 0x777777 }, { 135, 0x7E7E7E }, { 143, 0x868686 }, { 151, 0x8E8F8F },
            { 159, 0x979797 }, { 167, 0x9F9F9F }, { 175, 0xA7A7A7 }, { 183, 0xB0B0B0 }, { 191, 0xB8B8B8 },
            { 199, 0xC1C1C1 }, { 207, 0xCACACA }, { 215, 0xD2D2D2 }, { 223, 0xDBDBDB }, { 231, 0xE4E4E4 },
            { 239, 0xEDEDED }, { 247, 0xF6F6F6 }, { 255, 0xFFFFFF },
        } },
        { "Iron", {
            { 0, 0x111111 }, { 8, 0x26120E }, { 16, 0x38100B }, { 24, 0x490C08 }, { 32, 0x590606 },
            { 40, 0x670204 }, { 48, 0x740203 }, { 56, 0x810202 }, { 64, 0x8D0302 }, { 72, 0x9A0403 },
            { 80, 0xA70603 }, { 88, 0xB50703 }, { 96, 0xC20A03 }, { 104, 0xCF0E03 }, { 112, 0xDC1604 },
            { 120, 0xE81E05 }, { 128, 0xF32B06 }, { 135, 0xFA3908 }, { 143, 0xFE4C0A }, { 151, 0xFF600D },
            { 159, 0xFF7110 }, { 167, 0xFE8113 }, { 175, 0xFD9015 }, { 183, 0xFB9F19 }, { 191, 0xF8AD1F },
            { 199, 0xF4BB27 }, { 207, 0xF1C837 }, { 215, 0xF3D354 }, { 223, 0xF6DC74 }, { 231, 0xFAE594 },
            { 239, 0xFDEEB7 }, { 247, 0xFFF6DA }, { 255, 0xFFFFFF },
        } },
        { "Volcano", {
            { 0, 0x3C3C3C }, { 8, 0x6C3030 }, { 16, 0x9C2020 }, { 24, 0xD01010 }, { 32, 0xFC0400 },
            { 40, 0xFC4400 }, { 48, 0xFC8400 }, { 56, 0xFCC400 }, { 64, 0xFCFC04 }, { 72, 0xFCFC44 },
            { 80, 0xFCFC84 }, { 88, 0xFCFCC4 }, { 96, 0xFCFCFC }, { 104, 0xFCECDC }, { 112, 0xFCDCBC },
            { 120, 0xFCCC9C }, { 128, 0xFCB87C }, { 135, 0xFCAC60 }, { 143, 0xFC9C40 }, { 151, 0xFC8C20 },
            { 159, 0xFC7800 }, { 167, 0xFC5C00 }, { 175, 0xFC3C00 }, { 183, 0xFC2000 }, { 191, 0xFC0000 },
            { 199, 0xE80000 }, { 207, 0xD00000 }, { 215, 0xB80000 }, { 223, 0xA00000 }, { 231, 0x881010 },
            { 239, 0x6C2020 }, { 247, 0x503030 }, { 255, 0x3C3C3C },
        } },
        { "Thermal", {
            { 0, 0x000008 }, { 8, 0x010646 }, { 16, 0x011463 }, { 24, 0x011E84 }, { 32, 0x002AA3 },
            { 40, 0x0134C5 }, { 48, 0x013FE2 }, { 56, 0x004AF7 }, { 64, 0x0059E9 }, { 72, 0x0072CA },
            { 80, 0x019094 }, { 88, 0x02AD5F }, { 96, 0x00CB24 }, { 104, 0x03E903 }, { 112, 0x48FB00 },
            { 120, 0x9FFB00 }, { 128, 0xD6FA02 }, { 135, 0xFDF401 }, { 143, 0xFBD800 }, { 151, 0xF8B700 },
            { 159, 0xFD9A00 }, { 167, 0xFC7F01 }, { 175, 0xFA5D00 }, { 183, 0xFC1A02 }, { 191, 0xFC0122 },
            { 199, 0xFC0150 }, { 207, 0xFB017F }, { 215, 0xFD01B0 }, { 223, 0xFC00DD }, { 231, 0xFF15FF },
            { 239, 0xF957FB }, { 247, 0xFAA2F9 }, { 255, 0xFCEEFB },
        } },
        { "Sunset", {
            { 0, 0x000C7D }, { 8, 0x00108B }, { 16, 0x001397 }, { 24, 0x0015A1 }, { 32, 0x0016A8 },
            { 40, 0x2915AA }, { 48, 0x5011A3 }, { 56, 0x6A0D9C }, { 64, 0x7E0896 }, { 72, 0x8F0491 },
            { 80, 0x9F028E }, { 88, 0xAE008A }, { 96, 0xBD0086 }, { 104, 0xCC0082 }, { 112, 0xDA007E },
            { 120, 0xE6087A }, { 128, 0xF11A75 }, { 135, 0xF92870 }, { 143, 0xFF386A }, { 151, 0xFF4964 },
            { 159, 0xFF5A5D }, { 167, 0xFF6C56 }, { 175, 0xFF7C4D }, { 183, 0xFF8A44 }, { 191, 0xFF9839 },
            { 199, 0xFFA52E }, { 207, 0xFFB126 }, { 215, 0xFFBC20 }, { 223, 0xFFC71D }, { 231, 0xFFD21C },
            { 239, 0xFFDC1D }, { 247, 0xFFE71F }, { 255, 0xFFF123 },
        } },
        { "Night Glow", {
            { 0, 0x000558 }, { 8, 0x00096B }, { 16, 0x000B7E }, { 24, 0x000D92 }, { 32, 0x0010A6 },
            { 40, 0x0013BA }, { 48, 0x0016CD }, { 56, 0x0019DE }, { 64, 0x001CEB }, { 72, 0x001EF4 },
            { 80, 0x001FFB }, { 88, 0x361FFF }, { 96, 0x5A1FFF }, { 104, 0x771FFF }, { 112, 0x8F1FFF },
            { 120, 0xA51EFF }, { 128, 0xB81EFF }, { 135, 0xC820FF }, { 143, 0xD728FF }, { 151, 0xE532FF },
            { 159, 0xEF3FFF }, { 167, 0xF84EFF }, { 175, 0xFD5EFF }, { 183, 0xFF70FF }, { 191, 0xFF81FF },
            { 199, 0xFF90FF }, { 207, 0xFF9EFF }, { 215, 0xFFACFF }, { 223, 0xFFB9FF }, { 231, 0xFFC6FF },
            { 239, 0xFFD2FF }, { 247, 0xFFDFFF }, { 255, 0xFEEBFE },
        } },
        { "Iron Bow", {
            { 0, 0x00000A }, { 8, 0x000052 }, { 16, 0x0A0070 }, { 24, 0x1C0081 }, { 32, 0x38008F },
            { 40, 0x4E0097 }, { 48, 0x64009B }, { 56, 0x7A009D }, { 64, 0x91009C }, { 72, 0xA6009A },
            { 80, 0xB30196 }, { 88, 0xBF0692 }, { 96, 0xC81088 }, { 104, 0xD11C76 }, { 112, 0xD92A60 },
            { 120, 0xE0373A }, { 128, 0xE64616 }, { 135, 0xEB5309 }, { 143, 0xEF6004 }, { 151, 0xF16B02 },
            { 159, 0xF47A00 }, { 167, 0xF88800 }, { 175, 0xFA9400 }, { 183, 0xFDA400 }, { 191, 0xFEB400 },
            { 199, 0xFEC300 }, { 207, 0xFECF04 }, { 215, 0xFFDB10 }, { 223, 0xFFE531 }, { 231, 0xFFEF63 },
            { 239, 0xFFF49A }, { 247, 0xFFF9CA }, { 255, 0xFFFFF6 },
        } },
        { "Ocean", {
            { 0, 0x00014E }, { 8, 0x00035E }, { 16, 0x05026E }, { 24, 0x0B027F }, { 32, 0x0F0190 },
            { 40, 0x1002A2 }, { 48, 0x0A04B5 }, { 56, 0x080AC6 }, { 64, 0x0C11D6 }, { 72, 0x1618E3 },
            { 80, 0x2022EE }, { 88, 0x272EF6 }, { 96, 0x2C3BFA }, { 104, 0x2F49FB }, { 112, 0x3056FC },
            { 120, 0x2F61FC }, { 128, 0x2D6DFD }, { 135, 0x2C76FE }, { 143, 0x2C81FE }, { 151, 0x2F8BFE },
            { 159, 0x3395FD }, { 167, 0x369FFD }, { 175, 0x35A9FC }, { 183, 0x31B4FC }, { 191, 0x2CBEFC },
            { 199, 0x29C8FC }, { 207, 0x2AD2FB }, { 215, 0x30DBFA }, { 223, 0x49E4F9 }, { 231, 0x65EBF8 },
            { 239, 0x80F2F7 }, { 247, 0x9AF9F6 }, { 255, 0xB3FFF6 },
        } },
        { "Arctic Pro", {
            { 0, 0x1058A4 }, { 8, 0x1C6DAE }, { 16, 0x2982B9 }, { 24, 0x3597C4 }, { 32, 0x42ACCE },
            { 40, 0x4EC1D9 }, { 48, 0x5BC2D1 }, { 56, 0x67B8C0 }, { 64, 0x74AEAF }, { 72, 0x80A49E },
            { 80, 0x8D9A8D }, { 88, 0x99907C }, { 96, 0xA6866B }, { 104, 0xB27C5A }, { 112, 0xBF7249 },
            { 120, 0xCC6838 }, { 128, 0xD86432 }, { 135, 0xE46432 }, { 143, 0xF06432 }, { 151, 0xFA6432 },
            { 159, 0xFA6432 }, { 167, 0xFA6432 }, { 175, 0xFA6432 }, { 183, 0xFA6436 }, { 191, 0xFA6E42 },
            { 199, 0xFA834F }, { 207, 0xFA985C }, { 215, 0xFAAD69 }, { 223, 0xFAC275 }, { 231, 0xFAD782 },
            { 239, 0xFAEC8F }, { 247, 0xFAF09C }, { 255, 0xFAF0A9 },
        } },
        { "Night Vision", {
            { 0, 0x011506 }, { 8, 0x051C06 }, { 16, 0x092206 }, { 24, 0x092905 }, { 32, 0x093005 },
            { 40, 0x093705 }, { 48, 0x0B3E05 }, { 56, 0x0D4505 }, { 64, 0x0F4C05 }, { 72, 0x115406 },
            { 80, 0x135B06 }, { 88, 0x156307 }, { 96, 0x176A08 }, { 104, 0x197209 }, { 112, 0x1B7A09 },
            { 120, 0x1D820A }, { 128, 0x1F8A0B }, { 135, 0x21910C }, { 143, 0x239A0D }, { 151, 0x25A20E },
            { 159, 0x27AA0F }, { 167, 0x29B310 }, { 175, 0x2BBC11 }, { 183, 0x2EC412 }, { 191, 0x30CD13 },
            { 199, 0x32D614 }, { 207, 0x34DF14 }, { 215, 0x39E715 }, { 223, 0x53EF16 }, { 231, 0x75F515 },
            { 239, 0x96FA15 }, { 247, 0xB7FE15 }, { 255, 0xD8FF15 },
        } },
        { "Forest", {
            { 0, 0x669B90 }, { 8, 0x6B9D8C }, { 16, 0x719E89 }, { 24, 0x77A085 }, { 32, 0x7EA281 },
            { 40, 0x84A37E }, { 48, 0x8CA47B }, { 56, 0x93A578 }, { 64, 0x9CA676 }, { 72, 0xA6A673 },
            { 80, 0xB1A672 }, { 88, 0xBAA671 }, { 96, 0xC2A66F }, { 104, 0xC9A76E }, { 112, 0xCEA86C },
            { 120, 0xD2AA6B }, { 128, 0xD4AC6A }, { 135, 0xD5AE69 }, { 143, 0xD7B16A }, { 151, 0xD8B36D },
            { 159, 0xD8B671 }, { 167, 0xD9B876 }, { 175, 0xD9BB7E }, { 183, 0xD8BE87 }, { 191, 0xD8C08F },
            { 199, 0xD8C398 }, { 207, 0xD7C5A1 }, { 215, 0xD7C8A9 }, { 223, 0xD7CAB2 }, { 231, 0xD6CDBA },
            { 239, 0xD6CFC3 }, { 247, 0xD5D2CC }, { 255, 0xD4D4D4 },
        } },
        { "Console", {
            { 0, 0x7A0403 }, { 8, 0x950D01 }, { 16, 0xAC1701 }, { 24, 0xC12302 }, { 32, 0xD23105 },
            { 40, 0xE14109 }, { 48, 0xEC530F }, { 56, 0xF56918 }, { 64, 0xFB8122 }, { 72, 0xFE992C },
            { 80, 0xFDAE35 }, { 88, 0xF7C13A }, { 96, 0xECD13A }, { 104, 0xDDE037 }, { 112, 0xCBED34 },
            { 120, 0xB7F735 }, { 128, 0xA1FD3D }, { 135, 0x8BFF4B }, { 143, 0x71FE5F }, { 151, 0x52FA7A },
            { 159, 0x35F394 }, { 167, 0x20EAAC }, { 175, 0x18DEC0 }, { 183, 0x1BD0D5 }, { 191, 0x27BEE9 },
            { 199, 0x35ABF8 }, { 207, 0x4196FF }, { 215, 0x4682F8 }, { 223, 0x476EE6 }, { 231, 0x4559CB },
            { 239, 0x4143A7 }, { 247, 0x3A2D79 }, { 255, 0x321543 },
        } },
        { "White Hot", {
            { 0, 0x101010 }, { 8, 0x171717 }, { 16, 0x1D1D1D }, { 24, 0x242424 }, { 32, 0x2B2B2B },
            { 40, 0x323232 }, { 48, 0x383838 }, { 56, 0x404040 }, { 64, 0x464646 }, { 72, 0x4D4D4D },
            { 80, 0x545454 }, { 88, 0x5B5B5B }, { 96, 0x626262 }, { 104, 0x686868 }, { 112, 0x6F6F6F },
            { 120, 0x767676 }, { 128, 0x7D7D7D }, { 135, 0x848484 }, { 143, 0x8A8A8A }, { 151, 0x919191 },
            { 159, 0x989898 }, { 167, 0x9F9F9F }, { 175, 0xA6A6A6 }, { 183, 0xADADAD }, { 191, 0xB4B4B4 },
            { 199, 0xBABABA }, { 207, 0xC1C1C1 }, { 215, 0xC8C8C8 }, { 223, 0xCFCFCF }, { 231, 0xD5D5D5 },
            { 239, 0xDCDCDC }, { 247, 0xE3E3E3 }, { 255, 0xEAEAEA },
        } },
        { "Aurora", {
            { 0, 0x1A0086 }, { 8, 0x1A0494 }, { 16, 0x1B0BA2 }, { 24, 0x1B14AF }, { 32, 0x1B1CBB },
            { 40, 0x1B24C6 }, { 48, 0x1C2DCF }, { 56, 0x1E37D5 }, { 64, 0x2043D7 }, { 72, 0x2150D1 },
            { 80, 0x2060BB }, { 88, 0x276DA4 }, { 96, 0x2F788E }, { 104, 0x368279 }, { 112, 0x3C8B64 },
            { 120, 0x439450 }, { 128, 0x4B9C41 }, { 135, 0x54A235 }, { 143, 0x61A92A }, { 151, 0x6FB020 },
            { 159, 0x7EB619 }, { 167, 0x8FBC16 }, { 175, 0xA0C118 }, { 183, 0xB1C61D }, { 191, 0xC0CC23 },
            { 199, 0xCFD12C }, { 207, 0xDCD738 }, { 215, 0xE7DD46 }, { 223, 0xEEE55A }, { 231, 0xF1ED76 },
            { 239, 0xF6F49B }, { 247, 0xFBFAC8 }, { 255, 0xFFFFFF },
        } },
        { "Red Alert", {
            { 0, 0xD2CDD7 }, { 8, 0xC9C4CF }, { 16, 0xC1BCC7 }, { 24, 0xB8B3BF }, { 32, 0xAFAAB8 },
            { 40, 0xA7A2B0 }, { 48, 0x9E99A8 }, { 56, 0x918B9A }, { 64, 0x827988 }, { 72, 0x726877 },
            { 80, 0x625665 }, { 88, 0x524554 }, { 96, 0x433342 }, { 104, 0x332231 }, { 112, 0x23101F },
            { 120, 0x2B0A1D }, { 128, 0x400A24 }, { 135, 0x510A29 }, { 143, 0x660A30 }, { 151, 0x7A0A36 },
            { 159, 0x8E0B3E }, { 167, 0xA20F4B }, { 175, 0xB51459 }, { 183, 0xC91967 }, { 191, 0xDD1E74 },
            { 199, 0xF02382 }, { 207, 0xF3398D }, { 215, 0xF74E99 }, { 223, 0xFA63A4 }, { 231, 0xFD78AF },
            { 239, 0xFF9BC3 }, { 247, 0xFFC8DD }, { 255, 0xFFF5F8 },
        } },
        { "Rainbow", {
            { 0, 0x0035F9 }, { 8, 0x0049E1 }, { 16, 0x0059CA }, { 24, 0x0067B3 }, { 32, 0x00739D },
            { 40, 0x1C7C89 }, { 48, 0x318476 }, { 56, 0x3B8C63 }, { 64, 0x3F944E }, { 72, 0x3F9D35 },
            { 80, 0x42A51B }, { 88, 0x55AB0D }, { 96, 0x6AAF0F }, { 104, 0x7EB412 }, { 112, 0x91B915 },
            { 120, 0xA3BD18 }, { 128, 0xB5C11B }, { 135, 0xC4C51E }, { 143, 0xD6C921 }, { 151, 0xE7CC23 },
            { 159, 0xF5CD25 }, { 167, 0xFCC522 }, { 175, 0xFEBB1D }, { 183, 0xFFB018 }, { 191, 0xFFA413 },
            { 199, 0xFF990D }, { 207, 0xFF8D07 }, { 215, 0xFF8002 }, { 223, 0xFF7300 }, { 231, 0xFF6500 },
            { 239, 0xFF5500 }, { 247, 0xFF4300 }, { 255, 0xFF2A00 },
        } },
        { "Rainbow Full", {
            { 0, 0x0035F9 }, { 8, 0x004DDC }, { 16, 0x005FBF }, { 24, 0x076FA4 }, { 32, 0x217B8B },
            { 40, 0x348573 }, { 48, 0x3D905A }, { 56, 0x409A3F }, { 64, 0x47A325 }, { 72, 0x5AAB13 },
            { 80, 0x72B111 }, { 88, 0x8AB714 }, { 96, 0xA1BC18 }, { 104, 0xB7C21B }, { 112, 0xCCC61F },
            { 120, 0xE1CA22 }, { 128, 0xF2CA24 }, { 135, 0xFAC423 }, { 143, 0xFDB820 }, { 151, 0xFEAA1C },
            { 159, 0xFE9D19 }, { 167, 0xFE8E15 }, { 175, 0xFD8012 }, { 183, 0xFD700F }, { 191, 0xFC5F0E },
            { 199, 0xFB4F16 }, { 207, 0xFD482B }, { 215, 0xFF504A }, { 223, 0xFF5D6C }, { 231, 0xFF6A8E },
            { 239, 0xFF77B1 }, { 247, 0xFF85D5 }, { 255, 0xFD92FA },
        } },
        { "Spectrum", {
            { 0, 0xFF00ED }, { 8, 0xFF00D7 }, { 16, 0xFF00C0 }, { 24, 0xFF00AA }, { 32, 0xFF0094 },
            { 40, 0xFF007E }, { 48, 0xFF006A }, { 56, 0xFF0054 }, { 64, 0xFF003E }, { 72, 0xFF0028 },
            { 80, 0xFF0012 }, { 88, 0xFF0400 }, { 96, 0xFF1B00 }, { 104, 0xFF3300 }, { 112, 0xFF4A00 },
            { 120, 0xFF6200 }, { 128, 0xFF7600 }, { 135, 0xFF8E00 }, { 143, 0xFFA600 }, { 151, 0xFFBD00 },
            { 159, 0xFFD500 }, { 167, 0xFFEC00 }, { 175, 0xF9FF00 }, { 183, 0xE2FF00 }, { 191, 0xCAFF00 },
            { 199, 0xB3FF00 }, { 207, 0x9BFF00 }, { 215, 0x86FF00 }, { 223, 0x6FFF00 }, { 231, 0x57FF00 },
            { 239, 0x40FF00 }, { 247, 0x28FF00 }, { 255, 0x11FF00 },
        } },
        { "Prism", {
            { 0, 0x310296 }, { 8, 0x2C1896 }, { 16, 0x282E96 }, { 24, 0x234696 }, { 32, 0x1E5D96 },
            { 40, 0x197396 }, { 48, 0x158996 }, { 56, 0x10A196 }, { 64, 0x36F000 }, { 72, 0x5DF000 },
            { 80, 0x84F000 }, { 88, 0xABF000 }, { 96, 0xD7F000 }, { 104, 0xFEF000 }, { 112, 0xFFCB00 },
            { 120, 0xFFA600 }, { 128, 0xFF7E00 }, { 135, 0xFF5900 }, { 143, 0xFF3400 }, { 151, 0xFF0F00 },
            { 159, 0xFF0B09 }, { 167, 0xFF201C }, { 175, 0xFF332D }, { 183, 0xFF473E }, { 191, 0xFF5A4F },
            { 199, 0xFF6D60 }, { 207, 0xFF8272 }, { 215, 0xFF9583 }, { 223, 0xFFA994 }, { 231, 0xFFBCA5 },
            { 239, 0xFFD1B8 }, { 247, 0xFFE4C9 }, { 255, 0xFFF8DA },
        } },
        { "Vivid", {
            { 0, 0xFF0000 }, { 8, 0xFF0033 }, { 16, 0xFF0066 }, { 24, 0xFF0099 }, { 32, 0xFF00CC },
            { 40, 0xEA00FF }, { 48, 0xBF00FF }, { 56, 0x9500FF }, { 64, 0x6A00FF }, { 72, 0x4000FF },
            { 80, 0x1500FF }, { 88, 0x002EFF }, { 96, 0x005DFF }, { 104, 0x008BFF }, { 112, 0x00B9FF },
            { 120, 0x00E8FF }, { 128, 0x00FFE8 }, { 135, 0x00FFD1 }, { 143, 0x00FFA2 }, { 151, 0x00FF74 },
            { 159, 0x00FF46 }, { 167, 0x00FF17 }, { 175, 0x2AFF00 }, { 183, 0x55FF00 }, { 191, 0x7FFF00 },
            { 199, 0xAAFF00 }, { 207, 0xD4FF00 }, { 215, 0xFFE800 }, { 223, 0xFFB900 }, { 231, 0xFF8B00 },
            { 239, 0xFF5D00 }, { 247, 0xFF2E00 }, { 255, 0xFF00FC },
        } },
        { "Blue White Red", {
            { 0, 0xFAAEF0 }, { 8, 0xFBB3F1 }, { 16, 0xFBB8F2 }, { 24, 0xFCBDF3 }, { 32, 0xFCC2F4 },
            { 40, 0xFDC8F5 }, { 48, 0xFDCDF6 }, { 56, 0xFED2F7 }, { 64, 0xFED7F8 }, { 72, 0xFEDCF9 },
            { 80, 0xFEE1FA }, { 88, 0xFFE6FB }, { 96, 0xFFEBFB }, { 104, 0xFFF0FC }, { 112, 0xFFF5FD },
            { 120, 0xFFFAFE }, { 128, 0xFEFFFF }, { 135, 0xF6FDFF }, { 143, 0xECFBFF }, { 151, 0xE2F8FF },
            { 159, 0xD8F6FF }, { 167, 0xCEF4FF }, { 175, 0xC3F1FF }, { 183, 0xB8EFFF }, { 191, 0xADECFF },
            { 199, 0xA1EAFF }, { 207, 0x94E8FF }, { 215, 0x86E5FF }, { 223, 0x78E3FF }, { 231, 0x67E0FF },
            { 239, 0x52DEFF }, { 247, 0x37DBFF }, { 255, 0x00D9FF },
        } },
        { "Blue Black Yellow", {
            { 0, 0xB38B1A }, { 8, 0xA9831C }, { 16, 0x9F7C1E }, { 24, 0x95741F }, { 32, 0x8B6D20 },
            { 40, 0x816521 }, { 48, 0x775E21 }, { 56, 0x6E5721 }, { 64, 0x645021 }, { 72, 0x5B4921 },
            { 80, 0x524221 }, { 88, 0x483B20 }, { 96, 0x3F3520 }, { 104, 0x362E1F }, { 112, 0x2E281E },
            { 120, 0x26231E }, { 128, 0x202121 }, { 135, 0x202328 }, { 143, 0x212933 }, { 151, 0x233040 },
            { 159, 0x24384C }, { 167, 0x233F59 }, { 175, 0x224767 }, { 183, 0x204E74 }, { 191, 0x1B5682 },
            { 199, 0x125E90 }, { 207, 0x00669F }, { 215, 0x006FAD }, { 223, 0x0077BC }, { 231, 0x007FCB },
            { 239, 0x0088DB }, { 247, 0x0091EA }, { 255, 0x0099FA },
        } },
        { "Diverging Rainbow", {
            { 0, 0xD70500 }, { 8, 0xDF1626 }, { 16, 0xE62242 }, { 24, 0xEC2D5D }, { 32, 0xF13778 },
            { 40, 0xF64092 }, { 48, 0xF94EA7 }, { 56, 0xFB5EA4 }, { 64, 0xFD6E99 }, { 72, 0xFE7E8C },
            { 80, 0xFE8B80 }, { 88, 0xFF9874 }, { 96, 0xFEA466 }, { 104, 0xFDB255 }, { 112, 0xFCBE44 },
            { 120, 0xF9C82D }, { 128, 0xEBCE12 }, { 135, 0xDDCB0E }, { 143, 0xCCC812 }, { 151, 0xB8C315 },
            { 159, 0xA7BF17 }, { 167, 0x95BA19 }, { 175, 0x80B51B }, { 183, 0x6CB11D }, { 191, 0x57AC1F },
            { 199, 0x41A52E }, { 207, 0x3B9D50 }, { 215, 0x349475 }, { 223, 0x1D8A98 }, { 231, 0x147EB8 },
            { 239, 0x1E70D6 }, { 247, 0x0F5FF4 }, { 255, 0x000000 },
        } },
        { "Alarm", {
            { 0, 0xE65041 }, { 8, 0xD84D3F }, { 16, 0xCB4A3D }, { 24, 0xBD473A }, { 32, 0xB04438 },
            { 40, 0xA34136 }, { 48, 0x963E33 }, { 56, 0x893B31 }, { 64, 0x7C382E }, { 72, 0x70352C },
            { 80, 0x63312A }, { 88, 0x572E27 }, { 96, 0x4B2B25 }, { 104, 0x3F2723 }, { 112, 0x342320 },
            { 120, 0x29201F }, { 128, 0x221F21 }, { 135, 0x202228 }, { 143, 0x212734 }, { 151, 0x232E40 },
            { 159, 0x23344D }, { 167, 0x233A5A }, { 175, 0x224168 }, { 183, 0x1F4776 }, { 191, 0x194E84 },
            { 199, 0x0F5592 }, { 207, 0x005CA1 }, { 215, 0x0063B0 }, { 223, 0x006ABF }, { 231, 0x0072CE },
            { 239, 0x0079DE }, { 247, 0x0080EE }, { 255, 0x0088FE },
        } },
        { "Alarm Green", {
            { 0, 0xFD5838 }, { 8, 0xEE5537 }, { 16, 0xDE5135 }, { 24, 0xCF4E34 }, { 32, 0xC04A32 },
            { 40, 0xB24730 }, { 48, 0xA3432E }, { 56, 0x95402D }, { 64, 0x873C2B }, { 72, 0x793829 },
            { 80, 0x6B3427 }, { 88, 0x5E3025 }, { 96, 0x502D23 }, { 104, 0x432822 }, { 112, 0x362420 },
            { 120, 0x2A211E }, { 128, 0x22201D }, { 135, 0x20241D }, { 143, 0x222B1E }, { 151, 0x25331F },
            { 159, 0x283B20 }, { 167, 0x2A4320 }, { 175, 0x2C4C21 }, { 183, 0x2E5421 }, { 191, 0x305D21 },
            { 199, 0x326621 }, { 207, 0x336E21 }, { 215, 0x347720 }, { 223, 0x35811F }, { 231, 0x368A1E },
            { 239, 0x36931C }, { 247, 0x369D1A }, { 255, 0x36A616 },
        } },
        { "Win PSK", {
            { 0, 0x000000 }, { 8, 0x000020 }, { 16, 0x000040 }, { 24, 0x000060 }, { 32, 0x000080 },
            { 40, 0x0000A0 }, { 48, 0x0000C0 }, { 56, 0x0000E0 }, { 64, 0x0000FF }, { 72, 0x0020FF },
            { 80, 0x0040FF }, { 88, 0x0060FF }, { 96, 0x0080FF }, { 104, 0x00A0FF }, { 112, 0x00C0FF },
            { 120, 0x00E0FF }, { 128, 0x00FFFF }, { 135, 0x1CFFE3 }, { 143, 0x3CFFC3 }, { 151, 0x5CFFA3 },
            { 159, 0x7CFF83 }, { 167, 0x9CFF63 }, { 175, 0xBCFF43 }, { 183, 0xDCFF23 }, { 191, 0xFCFF03 },
            { 199, 0xFFFF1C }, { 207, 0xFFFF3C }, { 215, 0xFFFF5C }, { 223, 0xFFFF7C }, { 231, 0xFFFF9C },
            { 239, 0xFFFFBC }, { 247, 0xFFFFDC }, { 255, 0xFFFFFF },
        } },
        { "Spectra", {
            { 0, 0x000000 }, { 8, 0x00002F }, { 16, 0x00005E }, { 24, 0x00008E }, { 32, 0x0000BD },
            { 40, 0x0000ED }, { 48, 0x001DFF }, { 56, 0x004DFF }, { 64, 0x007CFF }, { 72, 0x00ABFF },
            { 80, 0x00DBFF }, { 88, 0x00FFF8 }, { 96, 0x00FFB8 }, { 104, 0x00FF78 }, { 112, 0x00FF38 },
            { 120, 0x00FF00 }, { 128, 0x3DFF00 }, { 135, 0x73FF00 }, { 143, 0xB1FF00 }, { 151, 0xEFFF00 },
            { 159, 0xFFEB00 }, { 167, 0xFFCA00 }, { 175, 0xFFA900 }, { 183, 0xFF8800 }, { 191, 0xFF6700 },
            { 199, 0xFF4600 }, { 207, 0xFF2600 }, { 215, 0xFF0500 }, { 223, 0xFF0014 }, { 231, 0xFF002F },
            { 239, 0xFF004A }, { 247, 0xFF0065 }, { 255, 0xFF0080 },
        } },
    };
    return SCHEMES;
}

// Blue, green, red: from http://eddiema.ca/2011/01/21/c-sharp-heatmaps/
std::array<unsigned char, 3> multicolor(int intensity)
{
    double val = intensity / 255.0;
    double r = 0;
    double g = 0;
    double b = 0;

    if (val <= 0.2) b = val / 0.2;
    else if (val <= 0.7) b = 1.0 - (val - 0.2) / 0.5;

    if (val >= 0.2 && val <= 0.6) g = (val - 0.2) / 0.4;
    else if (val > 0.6 && val <= 0.9) g = 1.0 - (val - 0.6) / 0.3;

    if (val >= 0.5) r = (val - 0.5) / 0.5;

    return { (unsigned char)(r * 255), (unsigned char)(g * 255), (unsigned char)(b * 255) };
}

std::array<unsigned char, 3> blend(const std::vector<Stop>& stops, int intensity)
{
    size_t next = 1;
    while (next < stops.size() - 1 && intensity > stops[next].intensity) next++;
    const Stop& from = stops[next - 1];
    const Stop& to = stops[next];
    double part = (double)(intensity - from.intensity) / (to.intensity - from.intensity);

    auto channel = [&](int shift) {
        int a = (int)((from.color >> shift) & 0xFF);
        int b = (int)((to.color >> shift) & 0xFF);
        return (unsigned char)std::lround(a + (b - a) * part);
    };
    return { channel(16), channel(8), channel(0) };
}

}

int waterfallSchemeCount()
{
    return (int)schemes().size();
}

int validWaterfallScheme(int scheme)
{
    return (scheme >= 0 && scheme < waterfallSchemeCount()) ? scheme : WATERFALL_DEFAULT_SCHEME;
}

const char* waterfallSchemeName(int scheme)
{
    return schemes()[validWaterfallScheme(scheme)].name;
}

WaterfallColors waterfallColors(int scheme)
{
    const std::vector<Stop>& stops = schemes()[validWaterfallScheme(scheme)].stops;
    WaterfallColors colors;
    for (int i = 0; i < (int)colors.size(); i++)
    {
        colors[i] = stops.empty() ? multicolor(i) : blend(stops, i);
    }
    return colors;
}
