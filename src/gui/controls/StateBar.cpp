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

#include <memory>

#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <wx/sizer.h>

#include "StateBar.h"
#include <wx/datetime.h>

#include "DarkTheme.h"
#include "FlatControls.h"

// "Hearing MONDRIAN", in a frame of the mode's colour, with a button to switch
// to it. A click anywhere on it does.
class HeardPill : public wxPanel
{
public:
    HeardPill(wxWindow* parent, std::function<void()> const& onSwitch)
        : wxPanel(parent)
    {
        constexpr int LEFT_DIP = 24; // the dot's there
        constexpr int GAP_DIP = 10;
        constexpr int EDGE_DIP = 2;

        SetBackgroundStyle(wxBG_STYLE_PAINT);
        DarkTheme::apply(this, DarkTheme::field(), DarkTheme::text());
        text_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
        text_->SetFont(text_->GetFont().Bold());
        text_->SetName("main.textHeard");
        DarkTheme::apply(text_, DarkTheme::field(), DarkTheme::text());
        switch_ = new FlatButton(this, _("Switch"), wxBU_EXACTFIT);
        switch_->SetName("main.btnSwitchMode");
        switch_->SetToolTip(_("Change to the mode that's heard"));

        auto sizer = new wxBoxSizer(wxHORIZONTAL);
        sizer->AddSpacer(FromDIP(LEFT_DIP));
        sizer->Add(text_, 0, static_cast<int>(wxALIGN_CENTER_VERTICAL) | static_cast<int>(wxRIGHT), FromDIP(GAP_DIP));
        sizer->Add(switch_, 0, static_cast<int>(wxALIGN_CENTER_VERTICAL) | static_cast<int>(wxTOP) | static_cast<int>(wxBOTTOM) | static_cast<int>(wxRIGHT), FromDIP(EDGE_DIP));
        SetSizer(sizer);

        switch_->Bind(wxEVT_BUTTON, [onSwitch](wxCommandEvent&) { onSwitch(); });
        for (wxWindow* window : { static_cast<wxWindow*>(this), static_cast<wxWindow*>(text_) })
        {
            window->Bind(wxEVT_LEFT_UP, [this, onSwitch](wxMouseEvent&) { if (canSwitch_) onSwitch(); });
        }
        Bind(wxEVT_PAINT, [this](wxPaintEvent&) { paint_(); });
    }

    void SetHeard(StateBar::Heard const& heard, bool showsButton)
    {
        canSwitch_ = heard.canSwitch;
        isNow_ = heard.isNow;
        colour_ = heard.colour;
        text_->SetLabelText(heard.text);
        text_->SetForegroundColour(isNow_ ? DarkTheme::text() : DarkTheme::mutedText());
        switch_->Show(canSwitch_ && showsButton);
        InvalidateBestSize();
        Layout();
        Refresh();
    }

private:
    wxStaticText* text_;
    FlatButton* switch_;
    wxColour colour_;
    bool isNow_ = false;
    bool canSwitch_ = false;

    void paint_()
    {
        constexpr int DOT_DIP = 10;
        constexpr int DOT_LEFT_DIP = 9;
        constexpr int CORNER_DIP = 5;

        wxAutoBufferedPaintDC dc(this);
        dc.SetBackground(wxBrush(GetParent()->GetBackgroundColour()));
        dc.Clear();
        std::unique_ptr<wxGraphicsContext> context(wxGraphicsContext::CreateFromUnknownDC(dc));
        if (context && colour_.IsOk())
        {
            wxSize size = GetClientSize();
            int dot = FromDIP(DOT_DIP);
            context->SetPen(wxPen(colour_, 1, isNow_ ? wxPENSTYLE_SOLID : wxPENSTYLE_SHORT_DASH));
            context->SetBrush(wxBrush(GetBackgroundColour()));
            context->DrawRoundedRectangle(0.5, 0.5, size.x - 2, size.y - 2, FromDIP(CORNER_DIP));
            context->SetPen(*wxTRANSPARENT_PEN);
            context->SetBrush(wxBrush(colour_));
            context->DrawEllipse(FromDIP(DOT_LEFT_DIP), (size.y - dot) / 2.0, dot, dot);
        }
    }
};

StateBar::StateBar(wxWindow* parent)
    : wxPanel(parent)
{
    constexpr float STATE_FONT_SCALE = 1.3f;
    constexpr float DOT_FONT_SCALE = 1.6f;
    constexpr int MARGIN_DIP = 6;
    constexpr int SIDE_DIP = 12;
    constexpr int DOT_GAP_DIP = 6;
    constexpr int CLOCK_GAP_DIP = 24;
    constexpr int HEARD_GAP_DIP = 16;
    constexpr int CLOCK_PERIOD_MS = 1000;
    constexpr int DETECT_HEIGHT_DIP = 22;

    DarkTheme::apply(this, DarkTheme::stopped(), DarkTheme::text());
    state_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
    state_->SetFont(state_->GetFont().Bold().Scaled(STATE_FONT_SCALE));
    state_->SetName("main.textState");
    pill_ = new HeardPill(this, [this]() { if (onSwitch) onSwitch(); });
    pill_->SetName("main.pillHeard");
    pill_->Hide();
    details_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
    details_->SetName("main.textHeardDetails");
    details_->SetToolTip(_("Score: how sure it is of the mode. 8 is just enough, 20 is beyond doubt.\nOffset: how far the station is above (+) or below (-) its place."));
    details_->Hide();
    detect_ = new FlatToggleButton(this, _("Detect mode"), DarkTheme::button());
    detect_->SetName("main.btnDetectMode");
    detect_->SetToolTip(_("Show which digital voice mode is heard, whatever mode is in use. It never changes the mode by itself."));
    detect_->Bind(wxEVT_TOGGLEBUTTON, [this](wxCommandEvent&) { if (onDetect) onDetect(detect_->GetValue()); });
    detect_->SetMinSize(wxSize(detect_->GetCompactWidth(), FromDIP(DETECT_HEIGHT_DIP)));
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
    margins->Add(state_, 0, static_cast<int>(wxALIGN_CENTER_VERTICAL) | static_cast<int>(wxTOP) | static_cast<int>(wxBOTTOM), FromDIP(MARGIN_DIP));
    margins->Add(pill_, 0, static_cast<int>(wxALIGN_CENTER_VERTICAL) | static_cast<int>(wxLEFT), FromDIP(HEARD_GAP_DIP));
    margins->Add(details_, 0, static_cast<int>(wxALIGN_CENTER_VERTICAL) | static_cast<int>(wxLEFT), FromDIP(HEARD_GAP_DIP));
    margins->AddStretchSpacer();
    margins->Add(detect_, 0, static_cast<int>(wxALIGN_CENTER_VERTICAL) | static_cast<int>(wxLEFT) | static_cast<int>(wxRIGHT), FromDIP(HEARD_GAP_DIP));
    margins->Add(modeDot_, 0, static_cast<int>(wxALIGN_CENTER_VERTICAL) | static_cast<int>(wxRIGHT), FromDIP(DOT_GAP_DIP));
    margins->Add(modeName_, 0, static_cast<int>(wxALIGN_CENTER_VERTICAL));
    margins->AddSpacer(FromDIP(CLOCK_GAP_DIP));
    margins->Add(clock_, 0, static_cast<int>(wxALIGN_CENTER_VERTICAL) | static_cast<int>(wxRIGHT), FromDIP(SIDE_DIP));
    margins->Add(localClock_, 0, static_cast<int>(wxALIGN_CENTER_VERTICAL));
    margins->AddSpacer(FromDIP(SIDE_DIP));
    SetSizer(margins);

    // What's heard comes and goes, which mustn't change how small the window
    // can be: fit_() leaves out what there's no room for.
    SetMinSize(wxSize(1, wxDefaultCoord));
    Bind(wxEVT_SIZE, [this](wxSizeEvent& event) { fit_(); event.Skip(); });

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
        fit_();
    }
}

void StateBar::SetDetecting(bool isDetecting)
{
    if (isDetecting != detect_->GetValue())
    {
        detect_->SetValue(isDetecting);
    }
}

void StateBar::SetHeard(Heard const& heard)
{
    if (!(heard == heard_))
    {
        heard_ = heard;
        details_->SetLabelText(heard.details);
        fit_();
    }
}

void StateBar::fit_()
{
    // Without the numbers if there isn't room, and then without the button (a
    // click on the rest does the same).
    pill_->SetHeard(heard_, true);
    pill_->Show(!heard_.text.empty());
    details_->Show(!heard_.details.empty());
    if (GetSizer()->CalcMin().x > GetClientSize().x)
    {
        details_->Hide();
    }
    if (GetSizer()->CalcMin().x > GetClientSize().x)
    {
        pill_->SetHeard(heard_, false);
    }
    Layout();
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
        for (wxWindow* window : { static_cast<wxWindow*>(this), static_cast<wxWindow*>(state_), static_cast<wxWindow*>(details_), static_cast<wxWindow*>(modeDot_), static_cast<wxWindow*>(modeName_), static_cast<wxWindow*>(clock_), static_cast<wxWindow*>(localClock_) })
        {
            DarkTheme::apply(window, colour, DarkTheme::text());
        }
    }
    modeDot_->Show(modeColour.IsOk());
    if (modeColour.IsOk())
    {
        modeDot_->SetForegroundColour(modeColour);
    }
    fit_();
    Refresh();
}
