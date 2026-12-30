//=========================================================================
// Name:            FlatControls.cpp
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

#include <algorithm>
#include <memory>

#include <wx/dcbuffer.h>
#include <wx/dcmemory.h>
#include <wx/graphics.h>

#include "FlatControls.h"
#include "DarkTheme.h"

#if defined(__WXMSW__)
#include <wx/msw/dc.h>
#include <wx/msw/wrapwin.h>
#endif // defined(__WXMSW__)

namespace
{
    constexpr int DOT_DIP = 9;
    constexpr int DOT_GAP_DIP = 7;
    constexpr double SUMMARY_SCALE = 0.92;

    void DrawDot(wxGraphicsContext& context, wxColour const& colour, double x, double y, double size)
    {
        context.SetPen(*wxTRANSPARENT_PEN);
        context.SetBrush(wxBrush(colour));
        context.DrawEllipse(x, y, size, size);
    }

#if defined(__WXMSW__)
    // Whether Windows is showing keyboard cues (focus, underlined letters):
    // it doesn't until the keyboard's used.
    bool ShowsCue(wxWindow* window, unsigned int hiddenFlag)
    {
        return (::SendMessage((HWND)window->GetHWND(), WM_QUERYUISTATE, 0, 0) & hiddenFlag) == 0;
    }

    // How a button of the given colour looks while it can't be used: a
    // coloured one is still told by its colour.
    wxColour DisabledColour(wxColour const& colour)
    {
        constexpr double SHARE = 0.45;

        wxColour card = DarkTheme::card();
        if (colour == DarkTheme::button())
        {
            return card;
        }
        return wxColour(
            wxColour::AlphaBlend(colour.Red(), card.Red(), SHARE),
            wxColour::AlphaBlend(colour.Green(), card.Green(), SHARE),
            wxColour::AlphaBlend(colour.Blue(), card.Blue(), SHARE));
    }

    void DrawFlatButton(wxAnyButton* button, WXDRAWITEMSTRUCT* item, bool isLit,
        wxColour const& dotColour = wxNullColour, wxString const& summary = wxString())
    {
        constexpr int PRESSED_LIGHTNESS = 85;
        constexpr int HOVER_LIGHTNESS = 112;
        constexpr double CORNER_DIP = 5;

        auto drawItem = (LPDRAWITEMSTRUCT)item;
        wxSize size = button->GetClientSize();
        if (size.x <= 0 || size.y <= 0)
        {
            return;
        }

        bool isEnabled = button->IsEnabled();
        wxColour fill = button->GetBackgroundColour();
        if (!isEnabled)
        {
            fill = DisabledColour(fill);
        }
        else if (drawItem->itemState & ODS_SELECTED)
        {
            fill = fill.ChangeLightness(PRESSED_LIGHTNESS);
        }
        else if (button->IsMouseInWindow())
        {
            fill = fill.ChangeLightness(HOVER_LIGHTNESS);
        }

        bool showsFocus = button->HasFocus() && ShowsCue(button, UISF_HIDEFOCUS);
        wxColour outline = showsFocus ? DarkTheme::text() :
            isEnabled && isLit ? DarkTheme::selectedBorder() : DarkTheme::border();

        wxString text;
        int accelerator = wxControl::FindAccelIndex(button->GetLabel(), &text);
        if (!ShowsCue(button, UISF_HIDEACCEL))
        {
            accelerator = wxNOT_FOUND;
        }

        // With a second line, the two are centred together.
        wxRect textRect(size);
        wxRect summaryRect(size);
        wxFont summaryFont = button->GetFont().GetBaseFont().Scaled(SUMMARY_SCALE);
        if (!summary.empty())
        {
            int summaryHeight = 0;
            button->GetTextExtent(summary, nullptr, &summaryHeight, nullptr, nullptr, &summaryFont);
            int labelHeight = button->GetTextExtent(text).y;
            textRect.y = (size.y - labelHeight - summaryHeight) / 2;
            textRect.height = labelHeight;
            summaryRect.y = textRect.y + labelHeight;
            summaryRect.height = summaryHeight;
        }

        // So are the dot and the label.
        double dotLeft = 0;
        double dotSize = button->FromDIP(DOT_DIP);
        if (dotColour.IsOk())
        {
            int dotSpace = button->FromDIP(DOT_DIP + DOT_GAP_DIP);
            dotLeft = std::max(0.0, (size.x - dotSpace - button->GetTextExtent(text).x) / 2.0);
            textRect.x += dotSpace;
            textRect.width -= dotSpace;
        }

        // Drawn off screen first, so it doesn't flicker.
        wxBitmap bitmap(size);
        wxMemoryDC dc(bitmap);
        dc.SetBackground(wxBrush(button->GetParent()->GetBackgroundColour()));
        dc.Clear();
        {
            std::unique_ptr<wxGraphicsContext> context(wxGraphicsContext::Create(dc));
            if (context)
            {
                context->SetPen(wxPen(outline));
                context->SetBrush(wxBrush(fill));
                context->DrawRoundedRectangle(0.5, 0.5, size.x - 2, size.y - 2, button->FromDIP((int)CORNER_DIP));
                if (dotColour.IsOk())
                {
                    DrawDot(*context, isEnabled ? dotColour : DisabledColour(dotColour), dotLeft, textRect.y + (textRect.height - dotSize) / 2, dotSize);
                }
            }
        }

        dc.SetFont(button->GetFont());
        dc.SetTextForeground(isEnabled ? button->GetForegroundColour() :
            button->GetBackgroundColour() == DarkTheme::button() ? DarkTheme::disabledText() : DarkTheme::mutedText());
        dc.DrawLabel(text, textRect, wxALIGN_CENTRE, accelerator);
        if (!summary.empty())
        {
            dc.SetFont(summaryFont);
            dc.SetTextForeground(!isEnabled ? DarkTheme::disabledText() : isLit ? DarkTheme::text() : DarkTheme::mutedText());
            dc.DrawLabel(summary, summaryRect, wxALIGN_CENTRE);
        }

        wxDCTemp target((WXHDC)drawItem->hDC, size);
        target.Blit(0, 0, size.x, size.y, &dc, 0, 0);
    }
#endif // defined(__WXMSW__)

    // For the lighter colour with the mouse over it.
    void RefreshOnHover(wxWindow* button, wxEvent& event)
    {
        if (event.GetEventObject() == button &&
            (event.GetEventType() == wxEVT_ENTER_WINDOW || event.GetEventType() == wxEVT_LEAVE_WINDOW))
        {
            button->Refresh(false);
        }
    }

    // (macOS doesn't let a button's text colour be relied on.)
    template<typename Button>
    void SetTextColour(Button* button, wxColour const& colour)
    {
#if defined(__APPLE__)
        (void)button;
        (void)colour;
#else
        button->Button::SetForegroundColour(colour);
#endif // defined(__APPLE__)
    }
}

//-------------------------------------------------------------------------
// FlatButton
//-------------------------------------------------------------------------
FlatButton::FlatButton(wxWindow* parent, const wxString& label, long style, wxWindowID id)
    : wxButton(parent, id, label, wxDefaultPosition, wxDefaultSize, style)
{
    wxButton::SetBackgroundColour(DarkTheme::button());
    SetTextColour<wxButton>(this, DarkTheme::text());
}

bool FlatButton::TryBefore(wxEvent& event)
{
    RefreshOnHover(this, event);
    return wxButton::TryBefore(event);
}

#if defined(__WXMSW__)
bool FlatButton::MSWOnDraw(WXDRAWITEMSTRUCT* item)
{
    DrawFlatButton(this, item, GetBackgroundColour() == DarkTheme::selected());
    return true;
}
#endif // defined(__WXMSW__)

//-------------------------------------------------------------------------
// FlatToggleButton
//-------------------------------------------------------------------------
FlatToggleButton::FlatToggleButton(wxWindow* parent, const wxString& label, const wxColour& normalColour, bool litWhenUp)
    : wxToggleButton(parent, wxID_ANY, label)
    , normalColour_(normalColour)
    , litWhenUp_(litWhenUp)
{
    updateColours_();
}

bool FlatToggleButton::SetBackgroundColour(const wxColour& colour)
{
    chosenBackground_ = colour;
    updateColours_();
    return true;
}

bool FlatToggleButton::SetForegroundColour(const wxColour& colour)
{
    chosenForeground_ = colour;
    updateColours_();
    return true;
}

void FlatToggleButton::SetValue(bool value)
{
    wxToggleButton::SetValue(value);
    updateColours_();
}

void FlatToggleButton::SetDot(const wxColour& colour)
{
    dotColour_ = colour;
#if defined(__WXMSW__)
    // (Room for it, which the button itself doesn't know about.)
    wxSize size = GetMinSize();
    size.x = std::max(size.x, GetBestSize().x + FromDIP(DOT_DIP + DOT_GAP_DIP));
    SetMinSize(size);
    Refresh();
#else
    int size = FromDIP(DOT_DIP);
    wxImage image(size, size);
    image.InitAlpha();
    std::fill_n(image.GetAlpha(), size * size, (unsigned char)wxIMAGE_ALPHA_TRANSPARENT);
    {
        std::unique_ptr<wxGraphicsContext> context(wxGraphicsContext::Create(image));
        if (context) DrawDot(*context, colour, 0, 0, size);
    }
    SetBitmap(wxBitmap(image));
    SetBitmapMargins(FromDIP(DOT_GAP_DIP) / 2, 0);
#endif // defined(__WXMSW__)
}

void FlatToggleButton::SetSummary(const wxString& summary)
{
    summary_ = summary;
#if defined(__WXMSW__)
    constexpr int PADDING_DIP = 10;

    wxFont font = GetFont().GetBaseFont().Scaled(SUMMARY_SCALE);
    wxSize size = GetMinSize();
    int width = 0;
    GetTextExtent(summary, &width, nullptr, nullptr, nullptr, &font);
    size.x = std::max(size.x, width + 2 * FromDIP(PADDING_DIP));
    SetMinSize(size);
    Refresh();
#else
    SetLabel(GetLabel() + "\n" + wxControl::EscapeMnemonics(summary));
#endif // defined(__WXMSW__)
}

bool FlatToggleButton::TryBefore(wxEvent& event)
{
    RefreshOnHover(this, event);
    if (event.GetEventType() == wxEVT_TOGGLEBUTTON && event.GetEventObject() == this)
    {
        updateColours_();
    }
    return wxToggleButton::TryBefore(event);
}

void FlatToggleButton::updateColours_()
{
    wxColour background = chosenBackground_.IsOk() ? chosenBackground_ :
        isLit_() ? DarkTheme::selected() : normalColour_;
    wxColour foreground = chosenForeground_.IsOk() ? chosenForeground_ : DarkTheme::text();

    if (background != GetBackgroundColour())
    {
        wxToggleButton::SetBackgroundColour(background);
    }
    if (foreground != GetForegroundColour())
    {
        SetTextColour<wxToggleButton>(this, foreground);
    }
}

#if defined(__WXMSW__)
bool FlatToggleButton::MSWOnDraw(WXDRAWITEMSTRUCT* item)
{
    DrawFlatButton(this, item, isLit_(), dotColour_, summary_);
    return true;
}
#endif // defined(__WXMSW__)

//-------------------------------------------------------------------------
// CardBox
//-------------------------------------------------------------------------
CardBox::CardBox(wxWindow* parent, const wxString& label)
    : wxStaticBox(parent, wxID_ANY, label)
    , title_(label)
{
    DarkTheme::apply(this, DarkTheme::card(), DarkTheme::mutedText());
}

void CardBox::SetStatus(const wxString& status, const wxColour& colour)
{
    if (status != status_ || colour != statusColour_)
    {
        status_ = status;
        statusColour_ = colour;
        SetLabel(status.empty() ? title_ : title_ + ": " + status); // (also for screen readers)
        Refresh();
    }
}

#if defined(__WXMSW__)
void CardBox::PaintForeground(wxDC& dc, const struct tagRECT& rc)
{
    constexpr int LABEL_LEFT_DIP = 8;
    constexpr int LABEL_TOP_DIP = 2;

    dc.SetPen(wxPen(DarkTheme::border()));
    dc.SetBrush(*wxTRANSPARENT_BRUSH);
    dc.DrawRectangle(0, 0, rc.right, rc.bottom);

    wxString text;
    int accelerator = wxControl::FindAccelIndex(title_, &text);
    if (!ShowsCue(this, UISF_HIDEACCEL))
    {
        accelerator = wxNOT_FOUND;
    }
    dc.SetFont(GetFont());
    dc.SetTextForeground(GetForegroundColour());
    dc.DrawLabel(text, wxRect(FromDIP(LABEL_LEFT_DIP), FromDIP(LABEL_TOP_DIP), rc.right, rc.bottom),
                 static_cast<int>(wxALIGN_LEFT) | static_cast<int>(wxALIGN_TOP), accelerator);
    if (!status_.empty())
    {
        dc.SetFont(GetFont().Bold());
        dc.SetTextForeground(statusColour_);
        dc.DrawLabel(status_, wxRect(0, FromDIP(LABEL_TOP_DIP), rc.right - FromDIP(LABEL_LEFT_DIP), rc.bottom),
                     static_cast<int>(wxALIGN_RIGHT) | static_cast<int>(wxALIGN_TOP));
    }
}
#endif // defined(__WXMSW__)

//-------------------------------------------------------------------------
// FlatComboCtrl
//-------------------------------------------------------------------------
FlatComboCtrl::FlatComboCtrl(wxWindow* parent, long style)
    : wxComboCtrl(parent, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, style)
{
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    Bind(wxEVT_PAINT, &FlatComboCtrl::onPaint_, this);
    DarkTheme::apply(this, DarkTheme::field(), DarkTheme::text());
}

void FlatComboCtrl::onPaint_(wxPaintEvent&)
{
    constexpr int TEXT_LEFT_DIP = 6;

    wxAutoBufferedPaintDC dc(this);
    DrawFlatCombo(dc, this, m_btnArea);

    if (GetTextCtrl() == nullptr) // (which draws its own)
    {
        wxRect textRect = m_tcArea;
        textRect.x += FromDIP(TEXT_LEFT_DIP);
        textRect.width -= FromDIP(TEXT_LEFT_DIP);
        wxDCClipper clip(dc, textRect);
        dc.SetFont(GetFont());
        dc.SetTextForeground(IsEnabled() ? GetForegroundColour() : DarkTheme::disabledText());
        dc.DrawLabel(GetValue(), textRect, static_cast<int>(wxALIGN_LEFT) | static_cast<int>(wxALIGN_CENTER_VERTICAL));
    }
}

void DrawFlatCombo(wxDC& dc, wxWindow* combo, wxRect const& arrowArea)
{
    constexpr int ARROW_DIP = 4;

    dc.SetPen(wxPen(combo->HasFocus() ? DarkTheme::selectedBorder() : DarkTheme::border()));
    dc.SetBrush(wxBrush(DarkTheme::field()));
    dc.DrawRectangle(combo->GetClientSize());

    int arrow = combo->FromDIP(ARROW_DIP);
    int middleX = arrowArea.x + arrowArea.width / 2;
    int middleY = arrowArea.y + arrowArea.height / 2;
    wxPoint points[] = { { middleX - arrow, middleY - arrow / 2 }, { middleX + arrow, middleY - arrow / 2 }, { middleX, middleY + arrow / 2 } };
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.SetBrush(wxBrush(combo->IsEnabled() ? DarkTheme::mutedText() : DarkTheme::disabledText()));
    dc.DrawPolygon(WXSIZEOF(points), points);
}

//-------------------------------------------------------------------------
// FlatGauge
//-------------------------------------------------------------------------
FlatGauge::FlatGauge(wxWindow* parent, int range, const wxSize& size)
    : wxGauge(parent, wxID_ANY, range, wxDefaultPosition, size, wxGA_SMOOTH)
{
#if defined(__WXMSW__)
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    Bind(wxEVT_PAINT, &FlatGauge::onPaint_, this);
#endif // defined(__WXMSW__)
    SetForegroundColour(DarkTheme::selectedBorder());
}

#if defined(__WXMSW__)
void FlatGauge::SetValue(int value)
{
    if (value != GetValue())
    {
        wxGauge::SetValue(value);
        Refresh(false);
    }
}

void FlatGauge::onPaint_(wxPaintEvent&)
{
    wxAutoBufferedPaintDC dc(this);
    wxSize size = GetClientSize();
    dc.SetPen(wxPen(DarkTheme::border()));
    dc.SetBrush(wxBrush(DarkTheme::field()));
    dc.DrawRectangle(size);

    int inside = size.x - 2;
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.SetBrush(wxBrush(GetForegroundColour()));
    dc.DrawRectangle(1, 1, inside * GetValue() / std::max(1, GetRange()), size.y - 2);
}
#endif // defined(__WXMSW__)
