//=========================================================================
// Name:            ColorsCombo.cpp
// Purpose:         Chooses the waterfall and spectrum's colours by how they look.
//
// License:
//
//  This program is free software; you can redistribute it and/or modify
//  it under the terms of the GNU Lesser General Public License version 2.1,
//  as published by the Free Software Foundation.  This program is
//  distributed in the hope that it will be useful, but WITHOUT ANY
//  WARRANTY; without even the implied warranty of MERCHANTABILITY or
//  FITNESS FOR A PARTICULAR PURPOSE.  See the GNU Lesser General Public
//  License for more details.
//
//  You should have received a copy of the GNU Lesser General Public License
//  along with this program; if not, see <http://www.gnu.org/licenses/>.
//
//=========================================================================

#include <wx/dcbuffer.h>

#include "ColorsCombo.h"
#include "DarkTheme.h"
#include "FlatControls.h"
#include "waterfall_colors.h"

namespace
{
    wxArrayString schemeNames()
    {
        wxArrayString names;
        for (int scheme = 0; scheme < waterfallSchemeCount(); scheme++)
        {
            names.Add(wxGetTranslation(wxString::FromUTF8(waterfallSchemeName(scheme))));
        }
        return names;
    }
}

ColorsCombo::ColorsCombo(wxWindow* parent)
    : wxOwnerDrawnComboBox(parent, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, schemeNames(), wxCB_READONLY)
{
    constexpr int LIST_WIDTH_DIP = 260;
    constexpr int LIST_HEIGHT_DIP = 320;

    SetBackgroundStyle(wxBG_STYLE_PAINT);
    Bind(wxEVT_PAINT, &ColorsCombo::onPaint_, this);
    DarkTheme::apply(this, DarkTheme::field(), DarkTheme::text());
    SetPopupMinWidth(FromDIP(LIST_WIDTH_DIP));
    SetPopupMaxHeight(FromDIP(LIST_HEIGHT_DIP));
    SetPopupAnchor(wxRIGHT); // (it's at the window's right edge)
}

void ColorsCombo::onPaint_(wxPaintEvent&)
{
    constexpr int MARGIN_DIP = 5;

    wxAutoBufferedPaintDC dc(this);
    DrawFlatCombo(dc, this, m_btnArea);
    if (GetSelection() != wxNOT_FOUND)
    {
        wxRect strip = m_tcArea;
        strip.x = 0;
        strip.width = m_btnArea.x;
        strip.y = 0;
        strip.height = GetClientSize().GetHeight();
        drawStrip_(dc, strip.Deflate(FromDIP(MARGIN_DIP)), GetSelection());
    }
}

void ColorsCombo::OnDrawItem(wxDC& dc, const wxRect& rect, int item, int flags) const
{
    constexpr int STRIP_WIDTH_DIP = 100;
    constexpr int MARGIN_DIP = 4;

    if (item == wxNOT_FOUND || (flags & wxODCB_PAINTING_CONTROL) != 0) return; // (see onPaint_())

    int margin = FromDIP(MARGIN_DIP);
    wxRect strip = rect;
    strip.Deflate(margin);
    strip.width = FromDIP(STRIP_WIDTH_DIP);
    drawStrip_(dc, strip, item);

    wxRect name = rect;
    name.x = strip.GetRight() + 2 * margin;
    name.width = rect.GetRight() - name.x;
    dc.SetTextForeground(DarkTheme::text());
    dc.DrawLabel(GetString((unsigned int)item), name, static_cast<int>(wxALIGN_LEFT) | static_cast<int>(wxALIGN_CENTER_VERTICAL));
}

void ColorsCombo::OnDrawBackground(wxDC& dc, const wxRect& rect, int, int flags) const
{
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.SetBrush(wxBrush((flags & wxODCB_PAINTING_SELECTED) != 0 ? DarkTheme::selected() : DarkTheme::field()));
    dc.DrawRectangle(rect);
}

wxCoord ColorsCombo::OnMeasureItem(size_t) const
{
    constexpr int PADDING_DIP = 8;
    return GetCharHeight() + FromDIP(PADDING_DIP);
}

void ColorsCombo::drawStrip_(wxDC& dc, const wxRect& rect, int scheme) const
{
    if (rect.width <= 0 || rect.height <= 0) return;

    WaterfallColors colors = waterfallColors(scheme);
    wxImage image(rect.width, rect.height, false);
    for (int x = 0; x < rect.width; x++)
    {
        auto const& color = colors[(std::size_t)x * colors.size() / (std::size_t)rect.width];
        for (int y = 0; y < rect.height; y++)
        {
            image.SetRGB(x, y, color[0], color[1], color[2]);
        }
    }
    dc.DrawBitmap(wxBitmap(image), rect.GetPosition());
}
