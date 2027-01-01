//=========================================================================
// Name:            StateBar.h
// Purpose:         What HamDV is doing, in a colour that can be seen across the room.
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

#ifndef STATE_BAR_H
#define STATE_BAR_H

#include <functional>

#include <wx/panel.h>
#include <wx/stattext.h>
#include <wx/timer.h>

class FlatToggleButton;

// Everything on it has a place of its own, whatever's shown: nothing moves when
// something else changes.
class StateBar : public wxPanel
{
public:
    explicit StateBar(wxWindow* parent);

    // (Cheap when nothing's changed.)
    void SetState(const wxString& state, const wxColour& colour);

    // What's heard, whatever the mode in use. (Cheap when nothing's changed.)
    struct Heard
    {
        bool isShown = false; // else its place is left empty
        wxString name;        // empty: nothing's heard
        wxColour colour;      // of the mode
        bool isNow = false;   // else it was a while ago
        wxString score;       // how sure that is (empty: not known), only in the tooltip
        wxString offset;
        wxString fading;      // how fast it is
        wxString fastest;     // the fastest of the last seconds, only in the tooltip

        bool operator==(Heard const& other) const
        {
            return isShown == other.isShown && name == other.name && colour == other.colour &&
                isNow == other.isNow && score == other.score && offset == other.offset &&
                fading == other.fading && fastest == other.fastest;
        }
    };
    void SetHeard(Heard const& heard);

    // The button that turns that on and off, and what's called when it's
    // clicked.
    void SetDetecting(bool isDetecting);
    std::function<void(bool)> onDetect;

private:
    wxStaticText* state_;
    int stateWidth_;
    wxStaticText* heardCaption_;
    wxStaticText* heardDot_;
    wxStaticText* heardName_;
    wxStaticText* offsetCaption_;
    wxStaticText* offset_;
    wxStaticText* fadingCaption_;
    wxStaticText* fading_;
    FlatToggleButton* detect_;
    Heard heard_;
    wxStaticText* clock_;
    wxStaticText* localClock_;
    wxTimer clockTimer_;

    void updateClock_();
    void fit_();
    void showHeard_();
    void updateHeardTips_(bool isOther);
    wxStaticText* addText_(const wxString& name, const wxString& longest, long align, bool isBold);
};

#endif // STATE_BAR_H
