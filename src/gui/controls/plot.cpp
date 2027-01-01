//==========================================================================
// Name:            plot.cpp
// Purpose:         Implements simple wxWidgets application with GUI.
// Created:         Apr. 9, 2012
// Authors:         David Rowe, David Witten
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
//==========================================================================
#include <string.h>
#include <algorithm>

#include <wx/wx.h>
#include <wx/app.h>
#include <wx/graphics.h>
#if defined(_WIN32)
#include <wx/rawbmp.h>
#include <wx/msw/wrapwin.h>
#endif // defined(_WIN32)

#include <algorithm>
#include <cmath>

#include "defines.h"

#include "DarkTheme.h"
#include "plot.h"
#include "spectrum_scale.h"

#if defined(__APPLE__)
extern void GivePlotOwnLayer(wxWindow* window); // plot_osx.mm
#endif // defined(__APPLE__)

BEGIN_EVENT_TABLE(PlotPanel, wxPanel)
    EVT_PAINT           (PlotPanel::OnPaint)
    EVT_MOTION          (PlotPanel::OnMouseMove)
    EVT_LEFT_DOWN       (PlotPanel::OnMouseLeftDown)
    EVT_LEFT_UP         (PlotPanel::OnMouseLeftUp)
    EVT_RIGHT_DOWN      (PlotPanel::OnMouseRightDown)
    EVT_MOUSEWHEEL      (PlotPanel::OnMouseWheelMoved)
    EVT_SIZE            (PlotPanel::OnSize)
    EVT_SHOW            (PlotPanel::OnShow)
END_EVENT_TABLE()
        
//-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=--=-=-=-=
// Class PlotPanel(wxFrame* parent) : wxPanel(parent)
//
// @class $(Name)
// @author $(User)
// @date $(Date)
// @file $(CurrentFileName).$(CurrentFileExt)
// @brief
//
//-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=--=-=-=-=
PlotPanel::PlotPanel(wxWindow* parent, const char* plotName) : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL, plotName)
{
    WXWIDGETS_SET_LAYOUT_DIRECTION;
    
    m_firstPass         = true;
    m_line_color        = 0;
    m_newdata           = false;
    m_clip              = false;
    m_use_bitmap        = true;
    m_rubberBand        = false;
    m_mouseDown         = false;
    sync_               = false;
    mistuneState_       = MistuneState::UNKNOWN;
    passbandLowHz_      = 0;
    passbandHighHz_     = 0;
    hasReadout_         = false;
    pointer_            = wxDefaultPosition;
    m_penGrid           = wxPen(wxColour(255, 255, 255, 45), 1);
    m_penSolid          = wxPen(wxColor(0x00, 0x00, 0x00), 1, wxPENSTYLE_SOLID);
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    m_label_size = 10.0;

    Bind(wxEVT_MOUSE_CAPTURE_LOST, [this](wxMouseCaptureLostEvent&) { endDrag_(); });
    Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent& event) {
        if (hasReadout_)
        {
            pointer_ = wxDefaultPosition;
            refreshData();
        }
        event.Skip();
    });

#if defined(__APPLE__)
    GivePlotOwnLayer(this);
#endif // defined(__APPLE__)
}

//-------------------------------------------------------------------------
// drawTuningIndicator_()
//-------------------------------------------------------------------------
void PlotPanel::drawTuningIndicator_(wxGraphicsContext* ctx, float rxFreqHz, float freqHzToPx, int dataX0)
{
    constexpr int LINE_WIDTH = 5;
    constexpr int SYMBOL_DISTANCE = 22; // clear of the frequency above the line

    // Below the frequencies, down to the plot itself.
    float top = PLOT_BORDER + YBOTTOM_OFFSET - 2 * YBOTTOM_TEXT_OFFSET;
    float bottom = PLOT_BORDER + YBOTTOM_OFFSET;

    float sum = 0.0;
    for (auto& f : rxOffsets_)
    {
        sum += f;
    }
    float averageOffset = rxOffsets_.size() == 0 ? 0 : sum / rxOffsets_.size();

    // get average offset and draw sync tuning line
    ctx->SetPen(wxPen(sync_ ? GREEN_COLOR : ORANGE_COLOR, LINE_WIDTH));
    int x = (rxFreqHz + averageOffset) * freqHzToPx;
    x += dataX0;
    ctx->StrokeLine(x, top, x, bottom);

    // If too high/low, draw the respective symbol next to the tuning line.
    wxString tuneSymbol;
    bool shiftLeft = false;

    switch (mistuneState_)
    {
        case MistuneState::TOO_HIGH:
            tuneSymbol = ">>>";
            shiftLeft = true;
            break;
        case MistuneState::TOO_LOW:
            tuneSymbol = "<<<";
            x += SYMBOL_DISTANCE;
            break;
        default:
            break;
    }

    if (tuneSymbol != "")
    {
        // (CreateFont allocates, so only do it when something's drawn.)
        ctx->SetFont(ctx->CreateFont(GetFont(), sync_ ? GREEN_COLOR : ORANGE_COLOR));

        if (shiftLeft)
        {
            // Make sure symbol doesn't overlap the tuning line
            wxDouble width = 0;
            wxDouble height = 0;
            wxDouble descent = 0;
            wxDouble externalLeading = 0;
            ctx->GetTextExtent(tuneSymbol, &width, &height, &descent, &externalLeading);
            x -= SYMBOL_DISTANCE + width;
        }

        ctx->DrawText(tuneSymbol, x, 0);
    }

    // red rx tuning line
    ctx->SetPen(wxPen(RED_COLOR, LINE_WIDTH));
    x = rxFreqHz * freqHzToPx;
    x += dataX0;
    ctx->StrokeLine(x, top, x, top + (bottom - top) / 2);
}

//-------------------------------------------------------------------------
// drawPassband_()
//-------------------------------------------------------------------------
void PlotPanel::drawPassband_(wxGraphicsContext* ctx, float rxFreqHz, float freqHzToPx, wxRect const& data, bool hasLines)
{
    constexpr int DIMMED_ALPHA = 110;
    constexpr int LINE_WIDTH = 2;

    if (passbandHighHz_ <= passbandLowHz_) return;

    auto [low, high] = passbandEdges_(rxFreqHz, freqHzToPx, data);

    ctx->SetPen(*wxTRANSPARENT_PEN);
    ctx->SetBrush(wxBrush(wxColour(0, 0, 0, DIMMED_ALPHA)));
    if (low > 0) ctx->DrawRectangle(data.x, data.y, low, data.height);
    if (high < data.width) ctx->DrawRectangle(data.x + high, data.y, data.width - high, data.height);

    if (!hasLines) return;
    ctx->SetPen(wxPen(passbandColour_, LINE_WIDTH));
    for (int edge : { low, high })
    {
        if (edge > 0 && edge < data.width)
        {
            ctx->StrokeLine(data.x + edge, data.y, data.x + edge, data.y + data.height);
        }
    }
}

//-------------------------------------------------------------------------
// drawPassbandArea_()
//-------------------------------------------------------------------------
void PlotPanel::drawPassbandArea_(wxGraphicsContext* ctx, float rxFreqHz, float freqHzToPx, wxRect const& data)
{
    constexpr int ALPHA = 50;

    if (passbandHighHz_ <= passbandLowHz_) return;

    auto [low, high] = passbandEdges_(rxFreqHz, freqHzToPx, data);
    ctx->SetPen(*wxTRANSPARENT_PEN);
    ctx->SetBrush(wxBrush(wxColour(passbandColour_.Red(), passbandColour_.Green(), passbandColour_.Blue(), ALPHA)));
    if (high > low) ctx->DrawRectangle(data.x + low, data.y, high - low, data.height);
}

std::pair<int, int> PlotPanel::passbandEdges_(float rxFreqHz, float freqHzToPx, wxRect const& data) const
{
    float shift = rxFreqHz == 0 ? 0 : rxFreqHz - FDMDV_FCENTRE;
    auto toX = [&](float freqHz) { return std::clamp((int)((freqHz + shift) * freqHzToPx), 0, data.width); };
    return { toX(passbandLowHz_), toX(passbandHighHz_) };
}

//-------------------------------------------------------------------------
// drawReadout_()
//-------------------------------------------------------------------------
void PlotPanel::drawReadout_(wxGraphicsContext* ctx, float freqHzToPx, wxRect const& data, float zeroHz, wxString const& details)
{
    constexpr int ROUNDED_TO_HZ = 10;
    constexpr int DISTANCE_DIP = 14;
    constexpr int PADDING_DIP = 6;
    constexpr int CORNER_DIP = 4;

    if (!data.Contains(pointer_)) return;

    int freqHz = (int)std::lround(((pointer_.x - data.x) / freqHzToPx - zeroHz) / ROUNDED_TO_HZ) * ROUNDED_TO_HZ;
    wxString text = wxString::Format("%d Hz, ", freqHz) + details;

    ctx->SetPen(wxPen(wxColour(255, 255, 255, 120), 1));
    ctx->StrokeLine(pointer_.x, data.y, pointer_.x, data.y + data.height);

    ctx->SetFont(ctx->CreateFont(GetFont(), DarkTheme::text()));
    double textWidth = 0, textHeight = 0;
    ctx->GetTextExtent(text, &textWidth, &textHeight);
    double width = textWidth + 2 * FromDIP(PADDING_DIP);
    double height = textHeight + FromDIP(PADDING_DIP);

    // On the other side of the pointer where there's no room.
    double left = pointer_.x + FromDIP(DISTANCE_DIP);
    double top = pointer_.y + FromDIP(DISTANCE_DIP);
    if (left + width > data.x + data.width) left = pointer_.x - FromDIP(DISTANCE_DIP) - width;
    if (top + height > data.y + data.height) top = pointer_.y - FromDIP(DISTANCE_DIP) - height;
    left = std::max(left, (double)data.x);
    top = std::max(top, (double)data.y);

    ctx->SetPen(wxPen(DarkTheme::border(), 1));
    ctx->SetBrush(wxBrush(DarkTheme::card()));
    ctx->DrawRoundedRectangle(left, top, width, height, FromDIP(CORNER_DIP));
    ctx->DrawText(text, left + FromDIP(PADDING_DIP), top + (height - textHeight) / 2);
}

//-------------------------------------------------------------------------
// ~PlotPanel()
//-------------------------------------------------------------------------
PlotPanel::~PlotPanel()
{
}

//-------------------------------------------------------------------------
// SetLabelSize()
//-------------------------------------------------------------------------
void PlotPanel::SetLabelSize(double size)
{
    m_label_size = size;
}

//-------------------------------------------------------------------------
// OnShow()
//-------------------------------------------------------------------------
void PlotPanel::OnShow(wxShowEvent&)
{
    this->Refresh();
}

//-------------------------------------------------------------------------
// OnMouseMove()
//-------------------------------------------------------------------------
void PlotPanel::OnMouseMove(wxMouseEvent& event)
{
    constexpr int DRAG_DIP = 4; // less is a click

    // (It can have become automatic meanwhile.)
    std::optional<int> level = pressedY_ ? draggableLevel() : std::nullopt;
    std::optional<float> dbPerPx = pressedY_ ? dragDbPerPx_(*pressedY_) : std::nullopt;
    if (pressedY_ && (!level || !dbPerPx)) endDrag_();
    if (pressedY_)
    {
        int y = event.GetPosition().y;
        if (!isDragging_ && std::abs(y - *pressedY_) >= FromDIP(DRAG_DIP))
        {
            isDragging_ = true;
            pressedY_ = y;
            dragFromLevel_ = *level;
            SetCursor(wxCursor(wxCURSOR_SIZENS));
        }
        else if (isDragging_)
        {
            int dragged = dragFromLevel_ + (int)std::lround((*pressedY_ - y) * *dbPerPx);
            onLevelDragged(std::clamp(dragged, SPECTRUM_MIN_SHIFT, SPECTRUM_MAX_SHIFT));
        }
    }

    if (hasReadout_)
    {
        pointer_ = event.GetPosition();
        refreshData();
    }
}

//-------------------------------------------------------------------------
// OnMouseLeftDown()
//-------------------------------------------------------------------------
void PlotPanel::OnMouseLeftDown(wxMouseEvent& event)
{
    int y = event.GetPosition().y;
    if (draggableLevel && draggableLevel() && dragDbPerPx_(y))
    {
        pressedY_ = y;
        if (!HasCapture()) CaptureMouse();
    }
}

void PlotPanel::endDrag_()
{
    pressedY_.reset();
    if (isDragging_)
    {
        isDragging_ = false;
        SetCursor(wxNullCursor);
    }
    if (HasCapture()) ReleaseMouse();
}

//-------------------------------------------------------------------------
// OnMouseRightDown()
//-------------------------------------------------------------------------
void PlotPanel::OnMouseRightDown(wxMouseEvent&)
{
    // Default implementation is empty.
}

//-------------------------------------------------------------------------
// OnMouseWheelMoved()
//-------------------------------------------------------------------------
void PlotPanel::OnMouseWheelMoved(wxMouseEvent&)
{
    // Default implementation is empty.
}

//-------------------------------------------------------------------------
// OnMouseLeftUp()
//-------------------------------------------------------------------------
void PlotPanel::OnMouseLeftUp(wxMouseEvent&)
{
    endDrag_();
    m_mouseDown = false;
}

//-------------------------------------------------------------------------
// paintEvent()
//
// Called by the system of by wxWidgets when the panel needs
// to be redrawn. You can also trigger this call by calling
// Refresh()/Update().
//-------------------------------------------------------------------------
void PlotPanel::OnPaint(wxPaintEvent & evt)
{
#if defined(_WIN32)
    // Paint into our own 32bpp DIB rather than wxWidgets' shared 24bpp buffer. GDI+ can
    // only rasterize straight into 32bpp bitmaps; with 24bpp, each primitive went through
    // GDI in the kernel instead, which was a large share of the GUI thread while the plots
    // repaint during TX.
    wxSize bufferSize = GetClientSize();
    bufferSize.IncTo(wxSize(1, 1));
    if (!paintBuffer_.IsOk() || paintBuffer_.GetSize() != bufferSize)
    {
        paintBuffer_.Create(bufferSize, 32);

        // wxGDIPlusRenderer::CreateContext() makes the alpha channel of a 32bpp bitmap
        // opaque, then clears its "has alpha" flag again, so it would redo that for the
        // whole buffer on every paint. Do it once here and leave the flag set.
        wxAlphaPixelData data(paintBuffer_);
        if (data)
        {
            wxAlphaPixelData::Iterator p(data);
            for (int y = 0; y < data.GetHeight(); y++)
            {
                wxAlphaPixelData::Iterator rowStart = p;
                for (int x = 0; x < data.GetWidth(); x++, ++p)
                {
                    p.Alpha() = wxALPHA_OPAQUE;
                }
                p = rowStart;
                p.OffsetY(data, 1);
            }
        }
        paintBuffer_.UseAlpha();
    }
#if wxCHECK_VERSION(3, 2, 0)
    // Copy the buffer to the window ourselves (see the end of this function) rather than
    // with wxBufferedPaintDC: wxWidgets copies a DIB section with StretchDIBits() (or
    // AlphaBlend(), as this one has an alpha channel), which was slower than BitBlt().
    // The memory DC is set up the same way as wxBufferedPaintDC's, so that text is laid
    // out for the window's DPI.
    wxPaintDC paintDC(this);
    wxMemoryDC dc(&paintDC);
    dc.SelectObject(paintBuffer_);
    dc.GetImpl()->SetWindow(this);
    dc.CopyAttributes(paintDC);
    dc.GetImpl()->InheritAttributes(this);
#else
    wxBufferedPaintDC dc(this, paintBuffer_);
#endif // wxCHECK_VERSION(3, 2, 0)
#else
    wxAutoBufferedPaintDC dc(this);
#endif // defined(_WIN32)

    bool repaintDataOnly = !repaintAll_(evt);
    if (!repaintDataOnly)
    {
        // TBD -- move to wxGraphicsContext?
        if (UseBgCol())
        {
            dc.SetBackground(wxBrush(marginColour_()));
        }
        dc.Clear();
    }
 
    wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
    if (gc != nullptr)
    {
        gc->SetInterpolationQuality(wxINTERPOLATION_NONE);
        draw(gc, repaintDataOnly);
        delete gc;
    }

#if defined(_WIN32) && wxCHECK_VERSION(3, 2, 0)
    // Only the invalidated area needs copying (just the plot area for repaintDataOnly).
    wxRect update = GetUpdateRegion().GetBox().Intersect(wxRect(bufferSize));
    ::BitBlt((HDC)paintDC.GetHDC(), update.x, update.y, update.width, update.height,
             (HDC)dc.GetHDC(), update.x, update.y, SRCCOPY);
#endif // defined(_WIN32) && wxCHECK_VERSION(3, 2, 0)
}

