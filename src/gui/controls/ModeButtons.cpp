//=========================================================================
// Name:            ModeButtons.cpp
// Purpose:         One button per digital voice mode, with the one in use down.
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

#include "ModeButtons.h"
#include "DarkTheme.h"
#include "FlatControls.h"

ModeButtons::ModeButtons(wxWindow* parent)
    : wxPanel(parent)
    , selection_(wxNOT_FOUND)
{
    DarkTheme::apply(this, DarkTheme::window(), DarkTheme::text());
    SetSizer(new wxBoxSizer(wxHORIZONTAL));
}

void ModeButtons::Clear()
{
    GetSizer()->Clear(true); // and the buttons
    modes_.clear();
    selection_ = wxNOT_FOUND;
    InvalidateBestSize();
}

void ModeButtons::Append(const wxString& label, const wxString& summary, const wxString& toolTip, void* clientData, const wxColour& color)
{
    constexpr int MIN_WIDTH_DIP = 96;
    constexpr int MIN_HEIGHT_DIP = 48;
    constexpr int GAP_DIP = 6;

    int index = (int)modes_.size();
    auto button = new FlatToggleButton(this, wxControl::EscapeMnemonics(label), DarkTheme::button());
    button->SetName(wxString::Format("main.btnMode%d", index));
    button->SetToolTip(toolTip);
    button->SetFont(button->GetFont().Bold());
    button->SetMinSize(FromDIP(wxSize(MIN_WIDTH_DIP, MIN_HEIGHT_DIP)));
    button->SetDot(color);
    button->SetSummary(summary);
    button->Bind(wxEVT_TOGGLEBUTTON, [this, index](wxCommandEvent&) { onClick_(index); });

    GetSizer()->Add(button, 0, static_cast<int>(wxRIGHT), FromDIP(GAP_DIP));
    modes_.push_back({button, clientData});
    InvalidateBestSize();
}

void ModeButtons::SetSelection(int index)
{
    selection_ = index;
    for (int mode = 0; mode < (int)modes_.size(); mode++)
    {
        modes_[mode].button->SetValue(mode == selection_);
    }
}

void ModeButtons::onClick_(int index)
{
    bool isOther = index != selection_;
    SetSelection(index); // (a click on the one in use would have let it up)
    if (isOther)
    {
        wxCommandEvent event(wxEVT_CHOICE, GetId());
        event.SetEventObject(this);
        event.SetInt(index);
        ProcessWindowEvent(event);
    }
}
