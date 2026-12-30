//=========================================================================
// Name:            DarkTabArt.cpp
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

#include <wx/dc.h>

#include "DarkTabArt.h"
#include "DarkTheme.h"

wxAuiTabArt* DarkTabArt::Clone()
{
    return new DarkTabArt(*this);
}

void DarkTabArt::DrawBackground(wxDC& dc, wxWindow*, const wxRect& rect)
{
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.SetBrush(wxBrush(DarkTheme::window()));
    dc.DrawRectangle(rect);
}

// (None of these tabs can be closed, so there's no button to draw.)
void DarkTabArt::DrawTab(wxDC& dc, wxWindow* wnd, const wxAuiNotebookPage& page, const wxRect& inRect,
                         int closeButtonState, wxRect* outTabRect, wxRect*, int* xExtent)
{
    constexpr int GAP_DIP = 2;
    constexpr int MARK_DIP = 2;

    wxSize size = GetTabSize(dc, wnd, page.caption, page.bitmap, page.active, closeButtonState, xExtent);
    wxRect tab(inRect.x, inRect.y, size.x, inRect.height);
    *outTabRect = tab;

    wxDCClipper clip(dc, inRect);
    wxRect face(tab.x, tab.y, tab.width - wnd->FromDIP(GAP_DIP), tab.height);
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.SetBrush(wxBrush(page.active ? DarkTheme::button() : DarkTheme::card()));
    dc.DrawRectangle(face);
    if (page.active)
    {
        dc.SetBrush(wxBrush(DarkTheme::selectedBorder()));
        dc.DrawRectangle(face.x, face.y, face.width, wnd->FromDIP(MARK_DIP));
    }

    dc.SetFont(page.active ? m_selectedFont : m_normalFont);
    dc.SetTextForeground(page.active ? DarkTheme::text() : DarkTheme::mutedText());
    dc.DrawLabel(page.caption, face, wxALIGN_CENTRE);
}
