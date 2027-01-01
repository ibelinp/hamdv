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

#include <algorithm>
#include <utility>
#include <initializer_list>

#include <wx/sizer.h>

#include "StateBar.h"
#include <wx/datetime.h>

#include "DarkTheme.h"
#include "FlatControls.h"

namespace {

const wxString& dash()
{
    static const wxString text = wxString::FromUTF8("\xe2\x80\x93");
    return text;
}

int widest(wxWindow* window, std::initializer_list<wxString> texts)
{
    int width = 0;
    for (auto& text : texts) width = std::max(width, window->GetTextExtent(text).x);
    return width;
}

} // namespace

// One that's always as wide as the longest text it can have.
wxStaticText* StateBar::addText_(const wxString& name, const wxString& longest, long align, bool isBold)
{
    auto text = new wxStaticText(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, align | static_cast<long>(wxST_NO_AUTORESIZE));
    if (isBold) text->SetFont(text->GetFont().Bold());
    text->SetName(name);
    text->SetMinSize(wxSize(text->GetTextExtent(longest).x + FromDIP(2), text->GetTextExtent(longest).y));
    return text;
}

StateBar::StateBar(wxWindow* parent)
    : wxPanel(parent)
{
    constexpr float STATE_FONT_SCALE = 1.3f;
    constexpr float DOT_FONT_SCALE = 1.6f;
    constexpr int MARGIN_DIP = 6;
    constexpr int SIDE_DIP = 12;
    constexpr int DOT_GAP_DIP = 6;
    constexpr int HEARD_GAP_DIP = 16;
    constexpr int NUMBER_GAP_DIP = 12;
    constexpr int CLOCK_PERIOD_MS = 1000;
    constexpr int DETECT_HEIGHT_DIP = 22;

    DarkTheme::apply(this, DarkTheme::stopped(), DarkTheme::text());
    state_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
    state_->SetFont(state_->GetFont().Bold().Scaled(STATE_FONT_SCALE));
    state_->SetName("main.textState");
    // (The longer ones, while transmitting, use the room of what's heard.)
    stateWidth_ = widest(state_, { _("Stopped"), _("Listening"), _("Receiving"), _("Transmitting") });

    const wxString longestMode = "MONDRIAN";
    const wxString offsetTip = _("How far the station is above (+) or below (-) its place");
    heardCaption_ = addText_("main.textHeardCaption", _("Detected:"), wxALIGN_LEFT, false);
    heardDot_ = new wxStaticText(this, wxID_ANY, wxString::FromUTF8("\xe2\x97\x8f"));
    heardDot_->SetFont(heardDot_->GetFont().Scaled(DOT_FONT_SCALE));
    heardDot_->Hide();
    heardName_ = addText_("main.textHeard", longestMode, wxALIGN_LEFT, true);
    offsetCaption_ = addText_("main.textOffsetCaption", _("Offset"), wxALIGN_LEFT, false);
    offset_ = addText_("main.textOffset", "+999 Hz", wxALIGN_RIGHT, false);
    fadingCaption_ = addText_("main.textFadingCaption", _("Fading"), wxALIGN_LEFT, false);
    fading_ = addText_("main.textFading", wxString::Format(_("very fast, %s Hz"), "0.00"), wxALIGN_LEFT, false);
    updateHeardTips_(true);
    for (auto text : { offsetCaption_, offset_ }) text->SetToolTip(offsetTip);
    detect_ = new FlatToggleButton(this, _("Detect mode"), DarkTheme::button());
    detect_->SetName("main.btnDetectMode");
    detect_->SetToolTip(_("Show which digital voice mode is heard, whatever mode is in use. It never changes the mode by itself."));
    detect_->Bind(wxEVT_TOGGLEBUTTON, [this](wxCommandEvent&) { if (onDetect) onDetect(detect_->GetValue()); });
    detect_->SetMinSize(wxSize(detect_->GetCompactWidth(), FromDIP(DETECT_HEIGHT_DIP)));
    clock_ = addText_("main.textClock", "88:88 UTC", wxALIGN_LEFT, true);
    clock_->SetForegroundColour(DarkTheme::text());
    clock_->SetToolTip(_("The time in UTC, as used in logs and reports"));
    localClock_ = addText_("main.textLocalClock", wxString::Format(_("%s local"), "88:88"), wxALIGN_LEFT, false);
    localClock_->SetForegroundColour(DarkTheme::text());
    localClock_->SetToolTip(_("This computer's time"));

    auto margins = new wxBoxSizer(wxHORIZONTAL);
    margins->AddSpacer(FromDIP(SIDE_DIP));
    margins->Add(state_, 0, static_cast<int>(wxALIGN_CENTER_VERTICAL) | static_cast<int>(wxTOP) | static_cast<int>(wxBOTTOM), FromDIP(MARGIN_DIP));
    constexpr int CENTRE = static_cast<int>(wxALIGN_CENTER_VERTICAL);
    constexpr int CENTRE_LEFT = CENTRE | static_cast<int>(wxLEFT);
    margins->Add(heardCaption_, 0, CENTRE_LEFT, FromDIP(HEARD_GAP_DIP));
    margins->Add(heardDot_, 0, CENTRE_LEFT | static_cast<int>(wxRESERVE_SPACE_EVEN_IF_HIDDEN), FromDIP(DOT_GAP_DIP));
    margins->Add(heardName_, 0, CENTRE_LEFT, FromDIP(DOT_GAP_DIP));
    margins->Add(offsetCaption_, 0, CENTRE_LEFT, FromDIP(NUMBER_GAP_DIP));
    margins->Add(offset_, 0, CENTRE_LEFT, FromDIP(DOT_GAP_DIP));
    margins->Add(fadingCaption_, 0, CENTRE_LEFT, FromDIP(NUMBER_GAP_DIP));
    margins->Add(fading_, 0, CENTRE_LEFT, FromDIP(DOT_GAP_DIP));
    margins->AddStretchSpacer();
    margins->Add(detect_, 0, static_cast<int>(wxALIGN_CENTER_VERTICAL) | static_cast<int>(wxLEFT) | static_cast<int>(wxRIGHT), FromDIP(HEARD_GAP_DIP));
    margins->Add(clock_, 0, static_cast<int>(wxALIGN_CENTER_VERTICAL) | static_cast<int>(wxRIGHT), FromDIP(SIDE_DIP));
    margins->Add(localClock_, 0, static_cast<int>(wxALIGN_CENTER_VERTICAL));
    margins->AddSpacer(FromDIP(SIDE_DIP));
    SetSizer(margins);

    // It mustn't make the window's smallest size larger: fit_() leaves out what
    // there's no room for.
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
        bool isOther = heard.name != heard_.name || heard.score.empty() != heard_.score.empty() || heard.fastest.empty() != heard_.fastest.empty();
        bool isNumberOther = heard.score != heard_.score || heard.fastest != heard_.fastest;
        heard_ = heard;
        showHeard_();
        if (isOther || isNumberOther) updateHeardTips_(isOther);
    }
}

// How sure the mode is isn't how good the signal is, so it's only here.
void StateBar::updateHeardTips_(bool isOther)
{
    // (Changing one while it's being read would close it.)
    if (!isOther && GetScreenRect().Contains(wxGetMousePosition())) return;

    wxString tip = _("The mode that's heard, or was in the last half minute (dimmed). HamDV can't receive RADE V1.");
    if (!heard_.name.empty() && !heard_.score.empty())
    {
        tip += "\n" + wxString::Format(
            _("How sure HamDV is that it's %s: %s (8 is just enough, 20 is beyond doubt). This isn't the signal's quality."),
            heard_.name, heard_.score);
    }
    heardName_->SetToolTip(tip);

    tip = _("How fast the signal fades, in Hz (Doppler spread). Steady is under 0.1, very fast is over 2. Not known in the first seconds, nor for RADE V2, which sends nothing to measure it by.");
    if (!heard_.fastest.empty())
    {
        tip += "\n" + wxString::Format(_("Fastest in the last 15 seconds: %s."), heard_.fastest);
    }
    for (auto text : { fadingCaption_, fading_ }) text->SetToolTip(tip);
}

// Only what's in each place changes here, never the places.
void StateBar::showHeard_()
{
    auto show = [this](wxStaticText* text, const wxString& label, const wxColour& colour)
    {
        wxString shown = heard_.isShown ? label : wxString();
        if (text->GetLabelText() != shown || text->GetForegroundColour() != colour)
        {
            text->SetForegroundColour(colour);
            text->SetLabelText(shown);
            text->Refresh();
        }
    };

    bool isHeard = !heard_.name.empty();
    wxColour colour = isHeard && heard_.isNow ? DarkTheme::text() : DarkTheme::mutedText();
    show(heardCaption_, _("Detected:"), DarkTheme::mutedText());
    show(heardName_, isHeard ? heard_.name : dash(), colour);
    show(offsetCaption_, _("Offset"), DarkTheme::mutedText());
    show(offset_, heard_.offset.empty() ? dash() : heard_.offset, colour);
    show(fadingCaption_, _("Fading"), DarkTheme::mutedText());
    show(fading_, heard_.fading.empty() ? dash() : heard_.fading, colour);
    wxColour dot = isHeard && heard_.isNow ? heard_.colour : DarkTheme::mutedText();
    if (heardDot_->GetForegroundColour() != dot)
    {
        heardDot_->SetForegroundColour(dot);
        heardDot_->Refresh();
    }
    if (heardDot_->IsShown() != (heard_.isShown && isHeard)) heardDot_->Show(heard_.isShown && isHeard);
}

// The numbers go if there isn't room for them, which only depends on how wide
// the window is.
void StateBar::fit_()
{
    state_->SetMinSize(wxSize(std::max(stateWidth_, state_->GetTextExtent(state_->GetLabelText()).x), wxDefaultCoord));
    for (auto text : { offsetCaption_, offset_, fadingCaption_, fading_ }) text->Show();
    for (auto pair : { std::make_pair(fadingCaption_, fading_), std::make_pair(offsetCaption_, offset_) })
    {
        if (GetSizer()->CalcMin().x <= GetClientSize().x) break;
        pair.first->Hide();
        pair.second->Hide();
    }
    Layout();
}

void StateBar::SetState(const wxString& state, const wxColour& colour)
{
    bool isRecoloured = colour != GetBackgroundColour();
    if (!isRecoloured && state_->GetLabelText() == state)
    {
        return;
    }

    state_->SetLabelText(state);
    if (isRecoloured)
    {
        for (wxWindow* window : std::initializer_list<wxWindow*>{ this, state_, heardCaption_, heardDot_, heardName_, offsetCaption_, offset_, fadingCaption_, fading_, clock_, localClock_ })
        {
            DarkTheme::apply(window, colour, DarkTheme::text());
        }
        showHeard_();
    }
    fit_();
    Refresh();
}
