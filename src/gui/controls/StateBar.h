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

class FlatButton;
class FlatToggleButton;
class HeardPill;

class StateBar : public wxPanel
{
public:
    explicit StateBar(wxWindow* parent);

    // modeColour is of the dot in front of the mode's name (wxNullColour: none).
    // (Cheap when nothing's changed.)
    void SetState(const wxString& state, const wxString& modeName, const wxColour& modeColour, const wxColour& colour);

    // What's heard, whatever the mode in use. (Cheap when nothing's changed.)
    struct Heard
    {
        wxString text;      // empty: nothing
        wxColour colour;    // of the mode
        bool isNow = false; // else it's a while ago
        bool canSwitch = false;
        wxString details;   // may be there without the rest

        bool operator==(Heard const& other) const
        {
            return text == other.text && colour == other.colour && isNow == other.isNow &&
                canSwitch == other.canSwitch && details == other.details;
        }
    };
    void SetHeard(Heard const& heard);

    // The button that turns that on and off, and what's called when it's
    // clicked, or the one to switch to the mode heard is.
    void SetDetecting(bool isDetecting);
    std::function<void(bool)> onDetect;
    std::function<void()> onSwitch;

private:
    wxStaticText* state_;
    HeardPill* pill_;
    wxStaticText* details_;
    FlatToggleButton* detect_;
    Heard heard_;
    wxStaticText* modeDot_;
    wxStaticText* modeName_;
    wxStaticText* clock_;
    wxStaticText* localClock_;
    wxTimer clockTimer_;

    void updateClock_();
    void fit_();
};

#endif // STATE_BAR_H
