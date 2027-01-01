#include <cstdlib>
#include <iostream>
#include <set>
#include <string>

#include "../waterfall_colors.h"
#include "../../../test/UnitTestCommon.h"

namespace {

using Color = std::array<unsigned char, 3>;

int schemeNamed(std::string const& name)
{
    for (int i = 0; i < waterfallSchemeCount(); i++)
    {
        if (name == waterfallSchemeName(i)) return i;
    }
    return -1;
}

// The settings file holds their numbers.
bool numbersStayTheSame()
{
    return schemeNamed("Multicolor") == 0 && schemeNamed("Black & White") == 1 &&
        schemeNamed("Blue Tint") == 2 && schemeNamed("Blue to Yellow") == 3 && schemeNamed("Viridis") == 4;
}

bool namesDiffer()
{
    std::set<std::string> names;
    for (int i = 0; i < waterfallSchemeCount(); i++) names.insert(waterfallSchemeName(i));
    return (int)names.size() == waterfallSchemeCount();
}

bool unknownNumbersAreTheDefault()
{
    return schemeNamed("Thermal") == WATERFALL_DEFAULT_SCHEME && validWaterfallScheme(-1) == WATERFALL_DEFAULT_SCHEME &&
        validWaterfallScheme(waterfallSchemeCount()) == WATERFALL_DEFAULT_SCHEME &&
        waterfallColors(9999) == waterfallColors(WATERFALL_DEFAULT_SCHEME);
}

bool colorsAreAsExpected()
{
    WaterfallColors multicolor = waterfallColors(0);
    WaterfallColors grey = waterfallColors(1);
    WaterfallColors n4ip = waterfallColors(schemeNamed("N4IP"));
    for (int i = 0; i < 256; i++)
    {
        if (grey[i] != Color{ (unsigned char)i, (unsigned char)i, (unsigned char)i }) return false;
    }
    return multicolor[0] == Color{ 0, 0, 0 } && multicolor[255] == Color{ 255, 0, 0 } &&
        n4ip[0] == Color{ 0, 0, 0 } && n4ip[255] == Color{ 128, 0, 0 };
}

// Nothing jumps from one intensity to the next, as a mistyped colour would.
bool colorsAreSmooth()
{
    bool result = true;
    for (int scheme = 0; scheme < waterfallSchemeCount(); scheme++)
    {
        WaterfallColors colors = waterfallColors(scheme);
        for (int i = 1; i < 256; i++)
        {
            for (int channel = 0; channel < 3; channel++)
            {
                if (std::abs(colors[i][channel] - colors[i - 1][channel]) > 40)
                {
                    std::cout << "[" << waterfallSchemeName(scheme) << " jumps at " << i << "] ";
                    result = false;
                }
            }
        }
    }
    return result;
}

}

int main()
{
    executeTestCase("numbersStayTheSame", numbersStayTheSame);
    executeTestCase("namesDiffer", namesDiffer);
    executeTestCase("unknownNumbersAreTheDefault", unknownNumbersAreTheDefault);
    executeTestCase("colorsAreAsExpected", colorsAreAsExpected);
    executeTestCase("colorsAreSmooth", colorsAreSmooth);
    return testResult();
}
