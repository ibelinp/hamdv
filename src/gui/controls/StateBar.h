//=========================================================================
// Name:            StateBar.h
// Purpose:         What HamDV is doing, in a colour that can be seen across the room.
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

#ifndef STATE_BAR_H
#define STATE_BAR_H

#include <wx/panel.h>
#include <wx/stattext.h>

class StateBar : public wxPanel
{
public:
    explicit StateBar(wxWindow* parent);

    // (Cheap when nothing's changed.)
    void SetState(const wxString& state, const wxString& modeName, const wxColour& colour);

private:
    wxStaticText* state_;
    wxStaticText* modeName_;
};

#endif // STATE_BAR_H
