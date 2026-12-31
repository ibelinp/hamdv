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

#include <wx/textctrl.h>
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

    void DrawDot(wxGraphicsContext& context, wxColour const& colour, double x, double y, double size)
    {
        context.SetPen(*wxTRANSPARENT_PEN);
        context.SetBrush(wxBrush(colour));
        context.DrawEllipse(x, y, size, size);
    }

#if defined(FLAT_CONTROLS_DRAWN)
    constexpr double SUMMARY_SCALE = 0.92;

#if defined(__WXMSW__)
    // Whether Windows is showing keyboard cues (focus, underlined letters):
    // it doesn't until the keyboard's used.
    bool ShowsCue(wxWindow* window, unsigned int hiddenFlag)
    {
        return (::SendMessage((HWND)window->GetHWND(), WM_QUERYUISTATE, 0, 0) & hiddenFlag) == 0;
    }
#endif // defined(__WXMSW__)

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

    struct ButtonState
    {
        bool isPressed;
        bool isUnderPointer;
        bool showsFocus;
        bool showsAccelerator;
    };

    // (Over whatever the button's on, which has to be there already.)
    void DrawButtonFace(wxDC& dc, wxAnyButton* button, ButtonState const& state, bool isLit,
        wxColour const& dotColour, wxString const& summary, wxColour const& edgeColour)
    {
        constexpr int PRESSED_LIGHTNESS = 85;
        constexpr int HOVER_LIGHTNESS = 112;
        constexpr double CORNER_DIP = 5;
        constexpr int EDGE_DIP = 2;

        wxSize size = button->GetClientSize();
        bool isEnabled = button->IsEnabled();
        wxColour fill = button->GetBackgroundColour();
        if (!isEnabled)
        {
            fill = DisabledColour(fill);
        }
        else if (state.isPressed)
        {
            fill = fill.ChangeLightness(PRESSED_LIGHTNESS);
        }
        else if (state.isUnderPointer)
        {
            fill = fill.ChangeLightness(HOVER_LIGHTNESS);
        }

        wxColour outline = state.showsFocus ? DarkTheme::text() :
            isEnabled && isLit ? DarkTheme::selectedBorder() : DarkTheme::border();

        wxString text;
        int accelerator = wxControl::FindAccelIndex(button->GetLabel(), &text);
        if (!state.showsAccelerator)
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

        {
            std::unique_ptr<wxGraphicsContext> context(wxGraphicsContext::CreateFromUnknownDC(dc));
            if (context)
            {
                context->SetPen(wxPen(outline));
                context->SetBrush(wxBrush(fill));
                context->DrawRoundedRectangle(0.5, 0.5, size.x - 2, size.y - 2, button->FromDIP((int)CORNER_DIP));
                if (edgeColour.IsOk())
                {
                    int width = button->FromDIP(EDGE_DIP);
                    context->SetPen(wxPen(edgeColour, width));
                    context->SetBrush(*wxTRANSPARENT_BRUSH);
                    context->DrawRoundedRectangle(width / 2.0, width / 2.0, size.x - width - 1, size.y - width - 1, button->FromDIP((int)CORNER_DIP));
                }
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
    }

#if defined(__WXMSW__)
    void DrawFlatButton(wxAnyButton* button, WXDRAWITEMSTRUCT* item, bool isLit,
        wxColour const& dotColour = wxNullColour, wxString const& summary = wxString(), wxColour const& edgeColour = wxNullColour)
    {
        auto drawItem = (LPDRAWITEMSTRUCT)item;
        wxSize size = button->GetClientSize();
        if (size.x <= 0 || size.y <= 0)
        {
            return;
        }

        ButtonState state;
        state.isPressed = (drawItem->itemState & ODS_SELECTED) != 0;
        state.isUnderPointer = button->IsMouseInWindow();
        state.showsFocus = button->HasFocus() && ShowsCue(button, UISF_HIDEFOCUS);
        state.showsAccelerator = ShowsCue(button, UISF_HIDEACCEL);

        // Drawn off screen first, so it doesn't flicker.
        wxBitmap bitmap(size);
        wxMemoryDC dc(bitmap);
        dc.SetBackground(wxBrush(button->GetParent()->GetBackgroundColour()));
        dc.Clear();
        DrawButtonFace(dc, button, state, isLit, dotColour, summary, edgeColour);

        wxDCTemp target((WXHDC)drawItem->hDC, size);
        target.Blit(0, 0, size.x, size.y, &dc, 0, 0);
    }
#else
    // A paint event that's handled takes the place of macOS's own drawing.
    // (macOS buffers it, and has drawn what the button's on.)
    void PaintFlatButton(wxAnyButton* button, bool isLit,
        wxColour const& dotColour = wxNullColour, wxString const& summary = wxString(), wxColour const& edgeColour = wxNullColour)
    {
        wxPaintDC dc(button);
        ButtonState state;
        state.isUnderPointer = button->GetClientRect().Contains(button->ScreenToClient(wxGetMousePosition()));
        state.isPressed = state.isUnderPointer && wxGetMouseState().LeftIsDown();
        state.showsFocus = button->HasFocus();
        state.showsAccelerator = false;
        DrawButtonFace(dc, button, state, isLit, dotColour, summary, edgeColour);
    }
#endif // defined(__WXMSW__)
#endif // defined(FLAT_CONTROLS_DRAWN)

    // For the lighter colour with the mouse over it.
    void RefreshOnHover(wxWindow* button, wxEvent& event)
    {
        if (event.GetEventObject() == button &&
            (event.GetEventType() == wxEVT_ENTER_WINDOW || event.GetEventType() == wxEVT_LEAVE_WINDOW))
        {
            button->Refresh(false);
        }
    }

}

//-------------------------------------------------------------------------
// FlatButton
//-------------------------------------------------------------------------
FlatButton::FlatButton(wxWindow* parent, const wxString& label, long style, wxWindowID id)
    : wxButton(parent, id, label, wxDefaultPosition, wxDefaultSize, style)
{
    wxButton::SetBackgroundColour(DarkTheme::button());
    wxButton::SetForegroundColour(DarkTheme::text());
#if defined(__APPLE__)
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    Bind(wxEVT_PAINT, [this](wxPaintEvent&) { PaintFlatButton(this, GetBackgroundColour() == DarkTheme::selected()); });
#endif // defined(__APPLE__)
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
#if defined(__APPLE__)
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    Bind(wxEVT_PAINT, [this](wxPaintEvent&) { PaintFlatButton(this, isLit_(), showsDot_ ? dotColour_ : wxNullColour, showsSummary_ ? summary_ : wxString(), edgeColour_); });
#endif // defined(__APPLE__)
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
#if defined(FLAT_CONTROLS_DRAWN)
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
    dotBitmap_ = wxBitmap(image);
    if (showsDot_) SetBitmap(dotBitmap_);
    SetBitmapMargins(FromDIP(DOT_GAP_DIP) / 2, 0);
#endif // defined(FLAT_CONTROLS_DRAWN)
}

void FlatToggleButton::SetEdge(const wxColour& colour)
{
    if (colour != edgeColour_)
    {
        edgeColour_ = colour;
        Refresh();
    }
}

void FlatToggleButton::SetSummary(const wxString& summary)
{
    summary_ = summary;
#if defined(FLAT_CONTROLS_DRAWN)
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
#endif // defined(FLAT_CONTROLS_DRAWN)
}

void FlatToggleButton::ShowSummary(bool show)
{
    if (show != showsSummary_)
    {
        showsSummary_ = show;
#if defined(FLAT_CONTROLS_DRAWN)
        Refresh();
#else
        wxString name = GetLabel().BeforeFirst('\n');
        SetLabel(show ? name + "\n" + wxControl::EscapeMnemonics(summary_) : name);
#endif // defined(FLAT_CONTROLS_DRAWN)
    }
}

int FlatToggleButton::GetCompactWidth() const
{
    constexpr int PADDING_DIP = 8;
    int dot = dotColour_.IsOk() ? FromDIP(DOT_DIP + DOT_GAP_DIP) : 0;
    return GetTextExtent(GetLabelText().BeforeFirst('\n')).x + dot + 2 * FromDIP(PADDING_DIP);
}

void FlatToggleButton::ShowDot(bool show)
{
    if (show != showsDot_)
    {
        showsDot_ = show;
#if defined(FLAT_CONTROLS_DRAWN)
        Refresh();
#else
        SetBitmap(show ? dotBitmap_ : wxNullBitmap);
#endif // defined(FLAT_CONTROLS_DRAWN)
    }
}

int FlatToggleButton::GetNarrowWidth() const
{
    constexpr int PADDING_DIP = 6;
    return GetTextExtent(GetLabelText().BeforeFirst('\n')).x + 2 * FromDIP(PADDING_DIP);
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
        wxToggleButton::SetForegroundColour(foreground);
    }
#if defined(__APPLE__)
    Refresh(); // (which setting them doesn't do there)
#endif // defined(__APPLE__)
}

#if defined(__WXMSW__)
bool FlatToggleButton::MSWOnDraw(WXDRAWITEMSTRUCT* item)
{
    DrawFlatButton(this, item, isLit_(), showsDot_ ? dotColour_ : wxNullColour, showsSummary_ ? summary_ : wxString(), edgeColour_);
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
        showLabel_();
    }
}

void CardBox::SetLabel(const wxString& label)
{
    if (label != title_)
    {
        title_ = label;
        showLabel_();
    }
}

void CardBox::showLabel_()
{
#if defined(__WXMSW__)
    // Windows draws its own frame and label right away otherwise, over what
    // PaintForeground() drew. (Allowing it again shows a hidden window.)
    bool shown = IsShown();
    if (shown) ::SendMessage((HWND)GetHWND(), WM_SETREDRAW, FALSE, 0);
#endif // defined(__WXMSW__)

    wxStaticBox::SetLabel(status_.empty() ? title_ : title_ + ": " + status_); // (also for screen readers)

#if defined(__WXMSW__)
    if (shown) ::SendMessage((HWND)GetHWND(), WM_SETREDRAW, TRUE, 0);
#endif // defined(__WXMSW__)
    Refresh();
}

#if defined(__APPLE__)
wxSize CardBox::DoGetBestSize() const
{
    // Enough for the label. What's in the box is up to its sizer.
    constexpr int LABEL_MARGINS_DIP = 24;
    wxSize label = GetTextExtent(GetLabelText());
    return wxSize(label.x + FromDIP(LABEL_MARGINS_DIP), label.y);
}
#endif // defined(__APPLE__)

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
    if (showsAsText_)
    {
        drawAsText_(dc);
    }
    else
    {
        DrawFlatCombo(dc, this, m_btnArea);
    }

    bool drawsText = GetTextCtrl() == nullptr || !GetTextCtrl()->IsShown(); // (it draws its own)
#if defined(__APPLE__)
    drawsText = drawsText || (showsAsText_ && !GetTextCtrl()->HasFocus()); // (see PositionTextCtrl())
#endif // defined(__APPLE__)
    if (drawsText)
    {
        wxRect textRect = m_tcArea;
        textRect.x += FromDIP(TEXT_LEFT_DIP);
        textRect.width -= FromDIP(TEXT_LEFT_DIP);
        wxDCClipper clip(dc, textRect);
        dc.SetFont(GetFont());
        dc.SetTextForeground(IsEnabled() || showsAsText_ ? GetForegroundColour() : DarkTheme::disabledText());
        dc.DrawLabel(GetValue(), textRect, static_cast<int>(wxALIGN_LEFT) | static_cast<int>(wxALIGN_CENTER_VERTICAL));
    }
}

#if defined(__APPLE__)
void FlatComboCtrl::SetRoomFor(const wxString& text)
{
    constexpr int SIDES_DIP = 24; // the text field's own margins, and ours
    constexpr int ABOVE_AND_BELOW_DIP = 10;

    wxSize size = GetTextExtent(text);
    SetMinSize(wxSize(size.x + m_btnArea.width + FromDIP(SIDES_DIP), size.y + FromDIP(ABOVE_AND_BELOW_DIP)));
}

void FlatComboCtrl::PositionTextCtrl(int textCtrlXAdjust, int textCtrlYAdjust)
{
    wxComboCtrl::PositionTextCtrl(textCtrlXAdjust, textCtrlYAdjust);

    // Until it's typed in, onPaint_() draws the text instead, without the box
    // that macOS puts around it. It's out of view rather than hidden, for it
    // to still get the focus from Tab.
    wxTextCtrl* text = GetTextCtrl();
    if (showsAsText_ && text != nullptr && !text->HasFocus())
    {
        text->Move(0, -2 * std::max(GetSize().y, text->GetSize().y));
    }
}
#endif // defined(__APPLE__)

void FlatComboCtrl::ShowAsText()
{
    showsAsText_ = true;
    DarkTheme::apply(this, DarkTheme::card(), DarkTheme::text());

#if defined(__APPLE__)
    if (wxTextCtrl* text = GetTextCtrl())
    {
        auto reposition = [this](wxFocusEvent& event) {
            CallAfter([this]() {
                PositionTextCtrl();
                Refresh();
            });
            event.Skip();
        };
        text->Bind(wxEVT_SET_FOCUS, reposition);
        text->Bind(wxEVT_KILL_FOCUS, reposition);
        text->Bind(wxEVT_TEXT, [this](wxCommandEvent& event) {
            Refresh();
            event.Skip();
        });
        Bind(wxEVT_LEFT_DOWN, [this, text](wxMouseEvent& event) {
            if (IsEnabled() && !m_btnArea.Contains(event.GetPosition()) && !text->HasFocus())
            {
                text->SetFocus();
                text->SelectAll();
            }
            else
            {
                event.Skip();
            }
        });
    }
    PositionTextCtrl();
#endif // defined(__APPLE__)

    // (Whichever of the two the pointer or the focus is on.)
    auto redraw = [this](wxEvent& event) {
        Refresh();
        event.Skip();
    };
    for (wxWindow* window : { static_cast<wxWindow*>(this), static_cast<wxWindow*>(GetTextCtrl()) })
    {
        if (window != nullptr)
        {
            window->Bind(wxEVT_ENTER_WINDOW, redraw);
            window->Bind(wxEVT_LEAVE_WINDOW, redraw);
            window->Bind(wxEVT_SET_FOCUS, redraw);
            window->Bind(wxEVT_KILL_FOCUS, redraw);
        }
    }
}

bool FlatComboCtrl::Enable(bool enable)
{
    bool changed = wxComboCtrl::Enable(enable);
    if (showsAsText_ && GetTextCtrl() != nullptr)
    {
        // Still there to be read when it can't be changed, which Windows
        // would show in grey on grey.
        GetTextCtrl()->Show(enable);
        Refresh();
    }
    return changed;
}

void FlatComboCtrl::drawAsText_(wxDC& dc)
{
    constexpr int ARROW_DIP = 4;
    constexpr int ARROW_WIDTH_DIP = 2;

    wxWindow* focus = FindFocus();
    bool isTypedIn = focus != nullptr && (focus == this || focus == GetTextCtrl());
    bool isUnderPointer = IsEnabled() && GetClientRect().Contains(ScreenToClient(wxGetMousePosition()));

#if defined(__APPLE__)
    // (The card isn't quite the colour that was asked for there.)
    dc.SetPen(isTypedIn ? wxPen(DarkTheme::selectedBorder()) : isUnderPointer ? wxPen(DarkTheme::border()) : *wxTRANSPARENT_PEN);
    dc.SetBrush(*wxTRANSPARENT_BRUSH);
#else
    dc.SetPen(wxPen(isTypedIn ? DarkTheme::selectedBorder() : isUnderPointer ? DarkTheme::border() : DarkTheme::card()));
    dc.SetBrush(wxBrush(DarkTheme::card()));
#endif // defined(__APPLE__)
    dc.DrawRectangle(GetClientSize());

    int arrow = FromDIP(ARROW_DIP);
    int middleX = m_btnArea.x + m_btnArea.width / 2;
    int middleY = m_btnArea.y + m_btnArea.height / 2;
    wxPoint points[] = { { middleX - arrow, middleY - arrow / 2 }, { middleX, middleY + arrow / 2 }, { middleX + arrow, middleY - arrow / 2 } };
    dc.SetPen(wxPen(!IsEnabled() ? DarkTheme::disabledText() : isUnderPointer ? DarkTheme::text() : DarkTheme::mutedText(),
                    FromDIP(ARROW_WIDTH_DIP)));
    dc.DrawLines(WXSIZEOF(points), points);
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
#if defined(FLAT_CONTROLS_DRAWN)
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    Bind(wxEVT_PAINT, &FlatGauge::onPaint_, this);
#endif // defined(FLAT_CONTROLS_DRAWN)
    SetForegroundColour(DarkTheme::selectedBorder());
}

void FlatGauge::SetGood(int good)
{
    good_ = std::max(1, good);
    Refresh(false);
}

#if defined(FLAT_CONTROLS_DRAWN)
namespace {

// From one colour (0) to the other (1).
wxColour blend(wxColour const& from, wxColour const& to, double amount)
{
    auto mix = [amount](unsigned char a, unsigned char b) { return static_cast<unsigned char>(a + (b - a) * amount); };
    return wxColour(mix(from.Red(), to.Red()), mix(from.Green(), to.Green()), mix(from.Blue(), to.Blue()));
}

} // namespace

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
    const wxColour weakest(0xe0, 0x4f, 0x3f);
    const wxColour strongest(0x7d, 0xf5, 0x9f);
    constexpr double DIMMED = 0.25;
    constexpr double WARNING_AT = 0.5; // of the way to good_

    wxAutoBufferedPaintDC dc(this);
    wxSize size = GetClientSize();
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.SetBrush(wxBrush(DarkTheme::card()));
    dc.DrawRectangle(size);

    int range = std::max(1, GetRange());
    int margin = FromDIP(3);
    int width = std::max(1, size.x - 2 * margin);
    double good = std::clamp((double)good_ / range, 0.01, 0.99);
    double warning = good * WARNING_AT;
    bool isShown = GetValue() > 0;
    for (int x = 0; x < width; x++)
    {
        double at = (double)x / width;
        wxColour colour = at < warning ? blend(weakest, DarkTheme::warningText(), at / warning)
            : at < good ? blend(DarkTheme::warningText(), DarkTheme::goodText(), (at - warning) / (good - warning))
            : blend(DarkTheme::goodText(), strongest, (at - good) / (1 - good));
        dc.SetBrush(wxBrush(isShown ? colour : blend(DarkTheme::field(), colour, DIMMED)));
        dc.DrawRectangle(margin + x, margin, 1, size.y - 2 * margin);
    }

    if (isShown)
    {
        int middle = margin + width * std::min(GetValue(), range) / range;
        int half = FromDIP(1);
        dc.SetBrush(wxBrush(DarkTheme::card()));
        dc.DrawRectangle(middle - 2 * half, 0, 4 * half + 1, size.y);
        dc.SetBrush(*wxWHITE_BRUSH);
        dc.DrawRectangle(middle - half, 0, 2 * half + 1, size.y);
    }
}
#endif // defined(FLAT_CONTROLS_DRAWN)
