//=========================================================================
// Name:            ColorsCombo.h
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

#ifndef COLORS_COMBO_H
#define COLORS_COMBO_H

#include <wx/odcombo.h>

// Lists the colour schemes in waterfall_colors.h, in the same order, each with
// a strip of its colours. Sends wxEVT_COMBOBOX when another one's chosen.
class ColorsCombo : public wxOwnerDrawnComboBox
{
public:
    explicit ColorsCombo(wxWindow* parent);

protected:
    void OnDrawItem(wxDC& dc, const wxRect& rect, int item, int flags) const override;
    void OnDrawBackground(wxDC& dc, const wxRect& rect, int item, int flags) const override;
    wxCoord OnMeasureItem(size_t item) const override;

private:
    void onPaint_(wxPaintEvent& event);
    void drawStrip_(wxDC& dc, const wxRect& rect, int scheme) const;
};

#endif // COLORS_COMBO_H
