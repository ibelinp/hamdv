//=========================================================================
// Name:            PageButtons.h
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

#ifndef PAGE_BUTTONS_H
#define PAGE_BUTTONS_H

#include <vector>

#include <wx/bookctrl.h>
#include <wx/panel.h>

class FlatToggleButton;

class PageButtons : public wxPanel
{
public:
    // One for each of the book's pages, all of which it has by now.
    PageButtons(wxWindow* parent, wxBookCtrlBase* book);

    // Shows the next or previous page for the keys that do that with tabs
    // (e.g. Ctrl+Tab), or returns false for any other.
    bool handleKey(wxKeyEvent const& event);

private:
    wxBookCtrlBase* book_;
    std::vector<FlatToggleButton*> buttons_;

    void showSelection_();
};

#endif // PAGE_BUTTONS_H
