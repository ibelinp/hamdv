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

#include <algorithm>

#include "ModeButtons.h"
#include "DarkTheme.h"
#include "FlatControls.h"

namespace {

constexpr int GAP_DIP = 4;

} // namespace

ModeButtons::ModeButtons(wxWindow* parent)
    : wxPanel(parent)
    , selection_(wxNOT_FOUND)
{
    DarkTheme::apply(this, DarkTheme::window(), DarkTheme::text());
    SetSizer(new wxBoxSizer(wxHORIZONTAL));
    Bind(wxEVT_SIZE, [this](wxSizeEvent&) { fit_(); });
}

void ModeButtons::Clear()
{
    GetSizer()->Clear(true); // and the buttons
    modes_.clear();
    SetMinSize(wxDefaultSize);
    selection_ = wxNOT_FOUND;
    InvalidateBestSize();
}

void ModeButtons::Append(const wxString& label, const wxString& summary, const wxString& toolTip, void* clientData, const wxColour& color)
{
    constexpr int MIN_WIDTH_DIP = 96;
    constexpr int MIN_HEIGHT_DIP = 48;
    int index = (int)modes_.size();
    auto button = new FlatToggleButton(this, wxControl::EscapeMnemonics(label), DarkTheme::button());
    button->SetName(wxString::Format("main.btnMode%d", index));
    button->SetToolTip(toolTip);
    button->SetFont(button->GetFont().Bold());
    button->SetMinSize(FromDIP(wxSize(MIN_WIDTH_DIP, MIN_HEIGHT_DIP)));
    button->SetDot(color);
    button->SetSummary(summary);
    button->Bind(wxEVT_TOGGLEBUTTON, [this, index](wxCommandEvent&) { onClick_(index); });

#if defined(__APPLE__)
    constexpr int FLAGS = static_cast<int>(wxRIGHT) | static_cast<int>(wxEXPAND); // as tall as there's room for
#else
    constexpr int FLAGS = static_cast<int>(wxRIGHT);
#endif // defined(__APPLE__)
    GetSizer()->Add(button, 0, FLAGS, FromDIP(GAP_DIP));
    modes_.push_back({button, clientData, std::max(button->GetMinSize().x, button->GetBestSize().x)});

    // What it needs at least, which is what the window's narrowest size goes by.
    wxSize size(0, 0);
    for (auto& mode : modes_)
    {
        size.x += mode.button->GetNarrowWidth() + FromDIP(GAP_DIP);
        size.y = std::max({size.y, mode.button->GetMinSize().y, mode.button->GetBestSize().y});
    }
    SetMinSize(size);
    fit_();
}

void ModeButtons::fit_()
{
    int gap = FromDIP(GAP_DIP);
    int fullWidth = 0;
    int compactWidth = 0;
    int narrowWidth = 0;
    for (auto& mode : modes_)
    {
        fullWidth += mode.fullWidth + gap;
        compactWidth += mode.button->GetCompactWidth() + gap;
        narrowWidth += mode.button->GetNarrowWidth() + gap;
    }

    int width = GetClientSize().x;
    bool isFull = width >= fullWidth;
    bool hasDots = width >= compactWidth;
    int spare = modes_.empty() ? 0 : std::max(0, width - (hasDots ? compactWidth : narrowWidth)) / (int)modes_.size();
    for (auto& mode : modes_)
    {
        mode.button->ShowSummary(isFull);
        mode.button->ShowDot(hasDots);
        int leastWidth = hasDots ? mode.button->GetCompactWidth() : mode.button->GetNarrowWidth();
        int buttonWidth = isFull ? mode.fullWidth : std::min(mode.fullWidth, leastWidth + spare);
        mode.button->SetMinSize(wxSize(buttonWidth, mode.button->GetMinSize().y));
        GetSizer()->SetItemMinSize(mode.button, buttonWidth, mode.button->GetMinSize().y);
    }
    Layout();
}

void ModeButtons::SetSelection(int index)
{
    selection_ = index;
    for (int mode = 0; mode < (int)modes_.size(); mode++)
    {
        modes_[mode].button->SetValue(mode == selection_);
    }
}

void ModeButtons::SetHeard(std::vector<int> const& heard, const wxColour& colour)
{
    for (int mode = 0; mode < (int)modes_.size(); mode++)
    {
        bool isHeard = std::find(heard.begin(), heard.end(), mode) != heard.end();
        modes_[mode].button->SetEdge(isHeard ? colour : wxNullColour);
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
