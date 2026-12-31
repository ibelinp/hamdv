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
// and the GUI tests see what they always have. Windows and macOS let us draw
// them; elsewhere they're only given the colours.
#if defined(__WXMSW__) || defined(__APPLE__)
#define FLAT_CONTROLS_DRAWN
#endif // defined(__WXMSW__) || defined(__APPLE__)

class FlatButton : public wxButton
{
public:
    FlatButton(wxWindow* parent, const wxString& label, long style = 0, wxWindowID id = wxID_ANY);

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

    // Puts a dot of this colour in front of the label.
    void SetDot(const wxColour& colour);

    // Marks it with an edge of this colour (wxNullColour: none). Not where the
    // button's drawn by the desktop.
    void SetEdge(const wxColour& colour, bool isDashed);

    // Puts a smaller line below the label.
    void SetSummary(const wxString& summary);

    // Without that line, the button only needs GetCompactWidth(), rather than
    // GetMinSize().
    void ShowSummary(bool show);
    int GetCompactWidth() const;

    // Without the dot either, it only needs GetNarrowWidth().
    void ShowDot(bool show);
    int GetNarrowWidth() const;

#if defined(__WXMSW__)
    bool MSWOnDraw(WXDRAWITEMSTRUCT* item) override;
#endif // defined(__WXMSW__)

protected:
    bool TryBefore(wxEvent& event) override;

private:
    wxColour dotColour_;
    wxBitmap dotBitmap_; // where the button draws itself
    bool showsDot_ = true;
    wxColour edgeColour_;
    bool isEdgeDashed_ = false;
    wxString summary_;
    bool showsSummary_ = true;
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

    // Follows the label: at the right in its own colour on Windows, "Label:
    // status" elsewhere. Empty: none.
    void SetStatus(const wxString& status, const wxColour& colour);

    void SetLabel(const wxString& label) override;

#if defined(__WXMSW__)
protected:
    void PaintForeground(wxDC& dc, const struct tagRECT& rc) override;
#elif defined(__APPLE__)
protected:
    // (macOS moves what's in a box when it's asked for the box's size.)
    wxSize DoGetBestSize() const override;
#endif // defined(__WXMSW__)

private:
    void showLabel_();

    wxString title_;
    wxString status_;
    wxColour statusColour_;
};

// (Its drop-down button and, if it's read-only, its text are drawn in the
// desktop's colours otherwise.)
class FlatComboCtrl : public wxComboCtrl
{
public:
    FlatComboCtrl(wxWindow* parent, long style);

    // For one that's mostly there to be read: what's chosen looks like text on
    // the card it's on, with a small arrow for the list, and only gets a box
    // under the pointer or while it's typed in. Call after SetPopupControl().
    void ShowAsText();

    bool Enable(bool enable = true) override;

#if defined(__APPLE__)
    // Makes it as wide as this text needs, and as tall as its font does:
    // macOS gives it the same height whatever its font.
    void SetRoomFor(const wxString& text);

protected:
    void PositionTextCtrl(int textCtrlXAdjust = 0, int textCtrlYAdjust = 0) override;
#endif // defined(__APPLE__)

private:
    bool showsAsText_ = false;

    void onPaint_(wxPaintEvent& event);
    void drawAsText_(wxDC& dc);
};

// Draws a combo box in the same way, all but what's chosen.
void DrawFlatCombo(wxDC& dc, wxWindow* combo, wxRect const& arrowArea);

class FlatGauge : public wxGauge
{
public:
    FlatGauge(wxWindow* parent, int range, const wxSize& size);

    // Drawn as a row of blocks (on Windows and macOS), each perBlock wide: red to amber
    // below lower, up to a brighter green from upper on. The ones not reached
    // are dimmed, for the scale to be seen.
    void SetBlocks(int perBlock, int lower, int upper);

#if defined(FLAT_CONTROLS_DRAWN)
    void SetValue(int value) override;

private:
    void onPaint_(wxPaintEvent& event);
#endif // defined(FLAT_CONTROLS_DRAWN)

private:
    int perBlock_ = 1;
    int lower_ = 0;
    int upper_ = 0;
};

#endif // FLAT_CONTROLS_H
