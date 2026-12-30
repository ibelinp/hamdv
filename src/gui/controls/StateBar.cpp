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
#include <wx/datetime.h>

#include "DarkTheme.h"

StateBar::StateBar(wxWindow* parent)
    : wxPanel(parent)
{
    constexpr float STATE_FONT_SCALE = 1.3f;
    constexpr float DOT_FONT_SCALE = 1.6f;
    constexpr int MARGIN_DIP = 6;
    constexpr int SIDE_DIP = 12;
    constexpr int DOT_GAP_DIP = 6;
    constexpr int CLOCK_GAP_DIP = 24;
    constexpr int CLOCK_PERIOD_MS = 1000;

    DarkTheme::apply(this, DarkTheme::stopped(), DarkTheme::text());
    state_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
    state_->SetFont(state_->GetFont().Bold().Scaled(STATE_FONT_SCALE));
    state_->SetName("main.textState");
    modeDot_ = new wxStaticText(this, wxID_ANY, wxString::FromUTF8("\xe2\x97\x8f")); // a filled circle
    modeDot_->SetFont(modeDot_->GetFont().Scaled(DOT_FONT_SCALE));
    modeName_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
    modeName_->SetName("main.textStateMode");
    clock_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
    clock_->SetFont(clock_->GetFont().Bold());
    clock_->SetForegroundColour(DarkTheme::text());
    clock_->SetToolTip(_("The time in UTC, as used in logs and reports"));
    clock_->SetName("main.textClock");
    localClock_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
    localClock_->SetForegroundColour(DarkTheme::text());
    localClock_->SetToolTip(_("This computer's time"));
    localClock_->SetName("main.textLocalClock");

    auto margins = new wxBoxSizer(wxHORIZONTAL);
    margins->AddSpacer(FromDIP(SIDE_DIP));
    margins->Add(state_, 1, static_cast<int>(wxALIGN_CENTER_VERTICAL) | static_cast<int>(wxTOP) | static_cast<int>(wxBOTTOM), FromDIP(MARGIN_DIP));
    margins->Add(modeDot_, 0, static_cast<int>(wxALIGN_CENTER_VERTICAL) | static_cast<int>(wxRIGHT), FromDIP(DOT_GAP_DIP));
    margins->Add(modeName_, 0, static_cast<int>(wxALIGN_CENTER_VERTICAL));
    margins->AddSpacer(FromDIP(CLOCK_GAP_DIP));
    margins->Add(clock_, 0, static_cast<int>(wxALIGN_CENTER_VERTICAL) | static_cast<int>(wxRIGHT), FromDIP(SIDE_DIP));
    margins->Add(localClock_, 0, static_cast<int>(wxALIGN_CENTER_VERTICAL));
    margins->AddSpacer(FromDIP(SIDE_DIP));
    SetSizer(margins);

    clockTimer_.Bind(wxEVT_TIMER, [this](wxTimerEvent&) { updateClock_(); });
    clockTimer_.Start(CLOCK_PERIOD_MS);
    updateClock_();
}

void StateBar::updateClock_()
{
    wxDateTime now = wxDateTime::UNow();
    wxString time = now.ToUTC().Format("%H:%M UTC");
    wxString localTime = wxString::Format(_("%s local"), now.Format("%H:%M"));
    if (time != clock_->GetLabelText() || localTime != localClock_->GetLabelText())
    {
        clock_->SetLabelText(time);
        localClock_->SetLabelText(localTime);
        Layout();
    }
}

void StateBar::SetState(const wxString& state, const wxString& modeName, const wxColour& modeColour, const wxColour& colour)
{
    bool isRecoloured = colour != GetBackgroundColour();
    if (!isRecoloured && state_->GetLabelText() == state && modeName_->GetLabelText() == modeName &&
        modeDot_->IsShown() == modeColour.IsOk() && (!modeColour.IsOk() || modeDot_->GetForegroundColour() == modeColour))
    {
        return;
    }

    state_->SetLabelText(state);
    modeName_->SetLabelText(modeName);
    if (isRecoloured)
    {
        for (wxWindow* window : { static_cast<wxWindow*>(this), static_cast<wxWindow*>(state_), static_cast<wxWindow*>(modeDot_), static_cast<wxWindow*>(modeName_), static_cast<wxWindow*>(clock_), static_cast<wxWindow*>(localClock_) })
        {
            DarkTheme::apply(window, colour, DarkTheme::text());
        }
    }
    modeDot_->Show(modeColour.IsOk());
    if (modeColour.IsOk())
    {
        modeDot_->SetForegroundColour(modeColour);
    }
    Layout();
    Refresh();
}
