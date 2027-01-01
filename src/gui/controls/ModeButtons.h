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
    // sharedWith is another mode's index, whose button this one's on too: a
    // click on it while it's in use goes to the next of its modes. While it
    // isn't in use, it's on the first of them.
    void Append(const wxString& label, const wxString& summary, const wxString& toolTip, void* clientData, const wxColour& color,
                int sharedWith = wxNOT_FOUND);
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
        int button; // index
        void* clientData;
        wxString label;
        wxString summary;
        wxString toolTip;
    };

    struct Button
    {
        FlatToggleButton* control;
        std::vector<int> modes;
        int shown;
        // For the longest of its modes, so that it doesn't change with them.
        int fullWidth;
        int compactWidth;
        int narrowWidth;
    };

    std::vector<Mode> modes_;
    std::vector<Button> buttons_;
    int selection_;

    void onClick_(int button);
    void show_(Button& button, int mode);
    void showPage_(Button& button);
    void fit_();
};

#endif // MODE_BUTTONS_H
