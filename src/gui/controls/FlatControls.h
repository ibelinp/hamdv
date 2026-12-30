//=========================================================================
// Name:            FlatControls.h
// Purpose:         Buttons and boxes in the main window's dark look.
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

#ifndef FLAT_CONTROLS_H
#define FLAT_CONTROLS_H

#include <wx/button.h>
#include <wx/combo.h>
#include <wx/gauge.h>
#include <wx/statbox.h>
#include <wx/tglbtn.h>

// These are the platform's own controls, so that keyboards, screen readers
// and the GUI tests see what they always have. Windows lets us draw them;
// elsewhere they're only given the colours.

class FlatButton : public wxButton
{
public:
    FlatButton(wxWindow* parent, const wxString& label, long style = 0);

#if defined(__WXMSW__)
    bool MSWOnDraw(WXDRAWITEMSTRUCT* item) override;
#endif // defined(__WXMSW__)

protected:
    bool TryBefore(wxEvent& event) override;
};

class FlatToggleButton : public wxToggleButton
{
public:
    // litWhenUp: for one that turns something off when it's down.
    FlatToggleButton(wxWindow* parent, const wxString& label, const wxColour& normalColour, bool litWhenUp = false);

    // wxNullColour goes back to this button's usual colours, which depend on
    // whether it's down.
    bool SetBackgroundColour(const wxColour& colour) override;
    bool SetForegroundColour(const wxColour& colour) override;
    void SetValue(bool value) override;

#if defined(__WXMSW__)
    bool MSWOnDraw(WXDRAWITEMSTRUCT* item) override;
#endif // defined(__WXMSW__)

protected:
    bool TryBefore(wxEvent& event) override;

private:
    wxColour normalColour_;
    bool litWhenUp_;
    wxColour chosenBackground_;
    wxColour chosenForeground_;

    bool isLit_() const { return GetValue() != litWhenUp_; }
    void updateColours_();
};

class CardBox : public wxStaticBox
{
public:
    CardBox(wxWindow* parent, const wxString& label);

#if defined(__WXMSW__)
protected:
    void PaintForeground(wxDC& dc, const struct tagRECT& rc) override;
#endif // defined(__WXMSW__)
};

// (Its drop-down button and, if it's read-only, its text are drawn in the
// desktop's colours otherwise.)
class FlatComboCtrl : public wxComboCtrl
{
public:
    FlatComboCtrl(wxWindow* parent, long style);

private:
    void onPaint_(wxPaintEvent& event);
};

class FlatGauge : public wxGauge
{
public:
    FlatGauge(wxWindow* parent, int range, const wxSize& size);

#if defined(__WXMSW__)
    void SetValue(int value) override;

private:
    void onPaint_(wxPaintEvent& event);
#endif // defined(__WXMSW__)
};

#endif // FLAT_CONTROLS_H
