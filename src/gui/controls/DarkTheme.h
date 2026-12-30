//=========================================================================
// Name:            DarkTheme.h
// Purpose:         The main window's colours.
//
// License:
//
//  This program is free software; you can redistribute it and/or modify
//  it under the terms of the GNU General Public License version 2.1,
//  as published by the Free Software Foundation.  This program is
//  distributed in the hope that it will be useful, but WITHOUT ANY
//  WARRANTY; without even the implied warranty of MERCHANTABILITY or
//  FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public
//  License for more details.
//
//=========================================================================

#ifndef DARK_THEME_H
#define DARK_THEME_H

#include <wx/colour.h>
#include <wx/window.h>

namespace DarkTheme
{
    inline wxColour window()         { return wxColour(0x12, 0x16, 0x1d); }
    inline wxColour card()           { return wxColour(0x19, 0x1f, 0x28); }
    inline wxColour field()          { return wxColour(0x0d, 0x10, 0x16); }
    inline wxColour border()         { return wxColour(0x32, 0x3c, 0x4a); }
    inline wxColour text()           { return wxColour(0xe6, 0xeb, 0xf2); }
    inline wxColour mutedText()      { return wxColour(0x94, 0xa1, 0xb3); }
    inline wxColour disabledText()   { return wxColour(0x66, 0x71, 0x80); }
    inline wxColour goodText()       { return wxColour(0x3d, 0xd6, 0x7a); }
    inline wxColour warningText()    { return wxColour(0xf0, 0xb4, 0x3c); }
    inline wxColour errorText()      { return wxColour(0xff, 0x6b, 0x6b); }

    inline wxColour button()         { return wxColour(0x26, 0x2f, 0x3c); }
    inline wxColour selected()       { return wxColour(0x1d, 0x4f, 0x7a); }
    inline wxColour selectedBorder() { return wxColour(0x37, 0x8a, 0xdd); }
    inline wxColour transmitButton() { return wxColour(0xc6, 0x28, 0x28); }
    inline wxColour startButton()    { return wxColour(0x1f, 0x7a, 0x46); }

    // The state bar's background.
    inline wxColour stopped()        { return wxColour(0x26, 0x2f, 0x3c); }
    inline wxColour listening()      { return wxColour(0x1c, 0x3f, 0x4f); }
    inline wxColour receiving()      { return wxColour(0x1f, 0x5b, 0x3c); }
    inline wxColour transmitting()   { return wxColour(0x9b, 0x2c, 0x2c); }
    inline wxColour ending()         { return wxColour(0x8a, 0x5a, 0x12); }

    inline void apply(wxWindow* window, wxColour const& background, wxColour const& foreground)
    {
        window->SetBackgroundColour(background);
        window->SetForegroundColour(foreground);
    }
}

#endif // DARK_THEME_H
