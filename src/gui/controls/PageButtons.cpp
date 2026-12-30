//=========================================================================
// Name:            PageButtons.cpp
// Purpose:         The buttons down the side of a window that choose its page.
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

#include "PageButtons.h"
#include "DarkTheme.h"
#include "FlatControls.h"

PageButtons::PageButtons(wxWindow* parent, wxBookCtrlBase* book)
    : wxPanel(parent)
    , book_(book)
{
    constexpr int MIN_WIDTH_DIP = 120;
    constexpr int MIN_HEIGHT_DIP = 32;
    constexpr int GAP_DIP = 4;

    DarkTheme::apply(this, DarkTheme::window(), DarkTheme::text());
    wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
    for (size_t page = 0; page < book_->GetPageCount(); page++)
    {
        auto button = new FlatToggleButton(this, wxControl::EscapeMnemonics(book_->GetPageText(page)), DarkTheme::window());
        button->SetMinSize(FromDIP(wxSize(MIN_WIDTH_DIP, MIN_HEIGHT_DIP)));
        button->Bind(wxEVT_TOGGLEBUTTON, [this, page](wxCommandEvent&) {
            book_->SetSelection(page);
            showSelection_(); // (a click on the one in use would have let it up)
        });
        sizer->Add(button, 0, static_cast<int>(wxEXPAND) | static_cast<int>(wxBOTTOM), FromDIP(GAP_DIP));
        buttons_.push_back(button);
    }
    SetSizer(sizer);

    // (It's also changed by the program, e.g. to show what needs correcting.)
    book_->Bind(wxEVT_BOOKCTRL_PAGE_CHANGED, [this](wxBookCtrlEvent& event) {
        showSelection_();
        event.Skip();
    });
    showSelection_();
}

bool PageButtons::handleKey(wxKeyEvent const& event)
{
    if (!event.ControlDown() || event.AltDown())
    {
        return false;
    }

    switch (event.GetKeyCode())
    {
        case WXK_TAB:
            book_->AdvanceSelection(!event.ShiftDown());
            return true;
        case WXK_PAGEDOWN:
            book_->AdvanceSelection(true);
            return true;
        case WXK_PAGEUP:
            book_->AdvanceSelection(false);
            return true;
        default:
            return false;
    }
}

void PageButtons::showSelection_()
{
    for (size_t page = 0; page < buttons_.size(); page++)
    {
        buttons_[page]->SetValue((int)page == book_->GetSelection());
    }
}
