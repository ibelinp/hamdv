//=========================================================================
// Name:            ModeButtons.h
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

#ifndef MODE_BUTTONS_H
#define MODE_BUTTONS_H

#include <vector>

#include <wx/panel.h>

class FlatToggleButton;

// Stands in for a wxChoice, with the same functions: sends
// wxEVT_CHOICE when another mode's clicked. Where there isn't room for the
// summaries, it only shows the names, and in the narrowest windows not even
// the dots.
class ModeButtons : public wxPanel
{
public:
    explicit ModeButtons(wxWindow* parent);

    void Clear();
    // color is of the dot in front of the name, and summary goes below it.
    void Append(const wxString& label, const wxString& summary, const wxString& toolTip, void* clientData, const wxColour& color);
    unsigned int GetCount() const { return modes_.size(); }
    void* GetClientData(unsigned int index) const { return modes_.at(index).clientData; }
    int GetSelection() const { return selection_; }
    void SetSelection(int index);

    // Gives the ones in heard (by index) an edge of this colour, and the
    // others none.
    void SetHeard(std::vector<int> const& heard, const wxColour& colour);

private:
    struct Mode
    {
        FlatToggleButton* button;
        void* clientData;
        int fullWidth;
    };

    std::vector<Mode> modes_;
    int selection_;

    void onClick_(int index);
    void fit_();
};

#endif // MODE_BUTTONS_H
