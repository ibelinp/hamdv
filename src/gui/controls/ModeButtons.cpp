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
    buttons_.clear();
    SetMinSize(wxDefaultSize);
    selection_ = wxNOT_FOUND;
    InvalidateBestSize();
}

void ModeButtons::Append(const wxString& label, const wxString& summary, const wxString& toolTip, void* clientData, const wxColour& color,
                         int sharedWith)
{
    constexpr int MIN_WIDTH_DIP = 96;
    constexpr int MIN_HEIGHT_DIP = 48;
    int index = (int)modes_.size();
    bool isShared = sharedWith != wxNOT_FOUND;
    int buttonIndex = isShared ? modes_.at(sharedWith).button : (int)buttons_.size();
    modes_.push_back({buttonIndex, clientData, wxControl::EscapeMnemonics(label), summary, toolTip});

    if (!isShared)
    {
        auto control = new FlatToggleButton(this, modes_.back().label, DarkTheme::button());
        control->SetName(wxString::Format("main.btnMode%d", index));
        control->SetFont(control->GetFont().Bold());
        control->SetMinSize(FromDIP(wxSize(MIN_WIDTH_DIP, MIN_HEIGHT_DIP)));
        control->SetDot(color);
        control->SetSummary(summary);
        control->Bind(wxEVT_TOGGLEBUTTON, [this, buttonIndex](wxCommandEvent&) { onClick_(buttonIndex); });

#if defined(__APPLE__)
        constexpr int FLAGS = static_cast<int>(wxRIGHT) | static_cast<int>(wxEXPAND); // as tall as there's room for
#else
        constexpr int FLAGS = static_cast<int>(wxRIGHT);
#endif // defined(__APPLE__)
        GetSizer()->Add(control, 0, FLAGS, FromDIP(GAP_DIP));
        buttons_.push_back({control, {}, wxNOT_FOUND, 0, 0, 0});
    }

    auto& button = buttons_[buttonIndex];
    button.modes.push_back(index);
    show_(button, index);
    button.fullWidth = std::max({button.fullWidth, button.control->GetMinSize().x, button.control->GetBestSize().x});
    button.compactWidth = std::max(button.compactWidth, button.control->GetCompactWidth());
    button.narrowWidth = std::max(button.narrowWidth, button.control->GetNarrowWidth());
    show_(button, button.modes.front());
    showPage_(button); // (there's one more now)

    // What it needs at least, which is what the window's narrowest size goes by.
    wxSize size(0, 0);
    for (auto& each : buttons_)
    {
        size.x += each.narrowWidth + FromDIP(GAP_DIP);
        size.y = std::max({size.y, each.control->GetMinSize().y, each.control->GetBestSize().y});
    }
    SetMinSize(size);
    fit_();
}

void ModeButtons::show_(Button& button, int mode)
{
    if (button.shown == mode) return;
    button.shown = mode;
    button.control->SetText(modes_[mode].label, modes_[mode].summary);
    button.control->SetToolTip(modes_[mode].toolTip);
    showPage_(button);
}

void ModeButtons::showPage_(Button& button)
{
    auto page = std::find(button.modes.begin(), button.modes.end(), button.shown) - button.modes.begin();
    button.control->SetPage((int)page, (int)button.modes.size());
}

void ModeButtons::fit_()
{
    int gap = FromDIP(GAP_DIP);
    int fullWidth = 0;
    int compactWidth = 0;
    int narrowWidth = 0;
    for (auto& button : buttons_)
    {
        fullWidth += button.fullWidth + gap;
        compactWidth += button.compactWidth + gap;
        narrowWidth += button.narrowWidth + gap;
    }

    int width = GetClientSize().x;
    bool isFull = width >= fullWidth;
    bool hasDots = width >= compactWidth;
    int spare = buttons_.empty() ? 0 : std::max(0, width - (hasDots ? compactWidth : narrowWidth)) / (int)buttons_.size();
    for (auto& button : buttons_)
    {
        button.control->ShowSummary(isFull);
        button.control->ShowDot(hasDots);
        int leastWidth = hasDots ? button.compactWidth : button.narrowWidth;
        int buttonWidth = isFull ? button.fullWidth : std::min(button.fullWidth, leastWidth + spare);
        button.control->SetMinSize(wxSize(buttonWidth, button.control->GetMinSize().y));
        GetSizer()->SetItemMinSize(button.control, buttonWidth, button.control->GetMinSize().y);
    }
    Layout();
}

void ModeButtons::SetSelection(int index)
{
    selection_ = index;
    for (int each = 0; each < (int)buttons_.size(); each++)
    {
        auto& button = buttons_[each];
        bool isInUse = index != wxNOT_FOUND && modes_.at(index).button == each;
        show_(button, isInUse ? index : button.modes.front());
        button.control->SetValue(isInUse);
    }
}

void ModeButtons::SetHeard(std::vector<int> const& heard, const wxColour& colour)
{
    for (auto& button : buttons_)
    {
        bool isHeard = std::any_of(button.modes.begin(), button.modes.end(), [&](int mode) {
            return std::find(heard.begin(), heard.end(), mode) != heard.end();
        });
        button.control->SetEdge(isHeard ? colour : wxNullColour);
    }
}

void ModeButtons::onClick_(int index)
{
    auto& modes = buttons_[index].modes;
    int mode = modes.front();
    auto current = std::find(modes.begin(), modes.end(), selection_);
    if (current != modes.end() && ++current != modes.end()) mode = *current;

    bool isOther = mode != selection_;
    SetSelection(mode); // (a click on the one in use would have let it up)
    if (isOther)
    {
        wxCommandEvent event(wxEVT_CHOICE, GetId());
        event.SetEventObject(this);
        event.SetInt(mode);
        ProcessWindowEvent(event);
    }
}
