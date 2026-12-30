//=========================================================================
// Name:            DarkTabArt.h
// Purpose:         The graphs' tabs in the main window's dark look.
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

#ifndef DARK_TAB_ART_H
#define DARK_TAB_ART_H

#include <wx/aui/auibook.h>

class DarkTabArt : public wxAuiSimpleTabArt
{
public:
    wxAuiTabArt* Clone() override;

    void DrawBackground(wxDC& dc, wxWindow* wnd, const wxRect& rect) override;
    void DrawTab(wxDC& dc, wxWindow* wnd, const wxAuiNotebookPage& page, const wxRect& inRect,
                 int closeButtonState, wxRect* outTabRect, wxRect* outButtonRect, int* xExtent) override;
};

#endif // DARK_TAB_ART_H
