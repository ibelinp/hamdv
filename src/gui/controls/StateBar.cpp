//=========================================================================
// Name:            StateBar.cpp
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

#include <wx/sizer.h>

#include "StateBar.h"
#include "DarkTheme.h"

StateBar::StateBar(wxWindow* parent)
    : wxPanel(parent)
{
    constexpr float STATE_FONT_SCALE = 1.3f;
    constexpr int MARGIN_DIP = 6;
    constexpr int SIDE_DIP = 12;

    DarkTheme::apply(this, DarkTheme::stopped(), DarkTheme::text());
    state_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
    state_->SetFont(state_->GetFont().Bold().Scaled(STATE_FONT_SCALE));
    state_->SetName("main.textState");
    modeName_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
    modeName_->SetName("main.textStateMode");

    auto margins = new wxBoxSizer(wxHORIZONTAL);
    margins->AddSpacer(FromDIP(SIDE_DIP));
    margins->Add(state_, 1, static_cast<int>(wxALIGN_CENTER_VERTICAL) | static_cast<int>(wxTOP) | static_cast<int>(wxBOTTOM), FromDIP(MARGIN_DIP));
    margins->Add(modeName_, 0, static_cast<int>(wxALIGN_CENTER_VERTICAL));
    margins->AddSpacer(FromDIP(SIDE_DIP));
    SetSizer(margins);
}

void StateBar::SetState(const wxString& state, const wxString& modeName, const wxColour& colour)
{
    bool isRecoloured = colour != GetBackgroundColour();
    if (!isRecoloured && state_->GetLabelText() == state && modeName_->GetLabelText() == modeName)
    {
        return;
    }

    state_->SetLabelText(state);
    modeName_->SetLabelText(modeName);
    if (isRecoloured)
    {
        for (wxWindow* window : { static_cast<wxWindow*>(this), static_cast<wxWindow*>(state_), static_cast<wxWindow*>(modeName_) })
        {
            DarkTheme::apply(window, colour, DarkTheme::text());
        }
    }
    Layout();
    Refresh();
}
