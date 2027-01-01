//==========================================================================
// Name:            plot_waterfall.cpp
// Purpose:         Implements a waterfall plot derivative of plot.
// Created:         June 23, 2012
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

#include <algorithm>
#include <atomic>
#include <cmath>
#include <string.h>
#include <wx/wx.h>

#include "defines.h"
#include "plot_spectrum.h"
#include "snr_colors.h"
#include "waterfall_row.h"
#include "waterfall_scale.h"

#define HZ_GRANULARITY 10

void clickTune(float frequency); // callback to pass new click freq
extern std::atomic<float> g_RxFreqOffsetHz;

constexpr int STR_LENGTH = 15;
    
BEGIN_EVENT_TABLE(PlotSpectrum, PlotPanel)
    EVT_MOTION          (PlotSpectrum::OnMouseMove)
    EVT_LEFT_DOWN       (PlotSpectrum::OnMouseLeftDown)
    EVT_LEFT_DCLICK     (PlotSpectrum::OnMouseLeftDoubleClick)
    EVT_LEFT_UP         (PlotSpectrum::OnMouseLeftUp)
    EVT_MIDDLE_DOWN     (PlotSpectrum::OnMouseMiddleDown)
    EVT_RIGHT_DCLICK    (PlotSpectrum::OnMouseRightDoubleClick)
    EVT_MOUSEWHEEL      (PlotSpectrum::OnMouseWheelMoved)
    EVT_PAINT           (PlotSpectrum::OnPaint)
    EVT_SHOW            (PlotSpectrum::OnShow)
    EVT_KEY_DOWN        (PlotSpectrum::OnKeyDown)
END_EVENT_TABLE()

//-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=--=-=-=-=
// Class PlotSpectrum
//
// @class $(Name)
// @author $(User)
// @date $(Date)
// @file $(CurrentFileName).$(CurrentFileExt)
// @brief
//
//-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=--=-=-=-=
PlotSpectrum::PlotSpectrum(wxWindow* parent, float *magdB, int n_magdB, 
                           float min_mag_db, float max_mag_db, bool clickTune): PlotPanel(parent)
{
    WXWIDGETS_SET_LAYOUT_DIRECTION;
    
    m_greyscale     = 0;
    hasReadout_     = true;
    m_Bufsz         = GetMaxClientSize();
    m_newdata       = false;
    m_firstPass     = true;
    m_line_color    = 0;
    m_numSampleAveraging = 1;
    leftOffset_ = 0;
    bottomOffset_ = 0;
    SetLabelSize(10.0);

    m_magdB         = magdB;
    m_n_magdB       = n_magdB;     // number of points in magdB that covers 0 ... MAX_F_HZ of spectrum
    m_max_mag_db    = max_mag_db;
    m_min_mag_db    = min_mag_db;
    m_rxFreq        = 0.0;
    m_clickTune     = clickTune;
    Bind(wxEVT_MOUSE_CAPTURE_LOST, [this](wxMouseCaptureLostEvent&) { endDrag_(); });
}

//----------------------------------------------------------------
// ~PlotSpectrum()
//----------------------------------------------------------------
PlotSpectrum::~PlotSpectrum()
{
}

//----------------------------------------------------------------
// OnSize()
//----------------------------------------------------------------
void PlotSpectrum::OnSize(wxSizeEvent&) {
    updateOffsets_();
}

void PlotSpectrum::updateOffsets_()
{
    // Determine correct left offset based on font size
    int text_w = 0;
    int text_h = 0;
    leftOffset_ = 0;
    bottomOffset_ = 0;
    if (!m_isFilled)
    {
        for(float mag=m_min_mag_db; mag<=m_max_mag_db; mag+=STEP_MAG_DB) {
            char buf[STR_LENGTH];
            snprintf(buf, STR_LENGTH, "%3.0fdB", mag);
            GetTextExtent(buf, &text_w, &text_h);
            leftOffset_ = std::max(leftOffset_, text_w);
            bottomOffset_ = std::max(bottomOffset_, text_h);
        }
    }
    else
    {
        // Room for any level, and lined up with the waterfall.
        GetTextExtent(PLOT_WIDEST_LABEL, &leftOffset_, &bottomOffset_);
    }
    bottomOffset_ = std::max(bottomOffset_, (int)YBOTTOM_OFFSET);
}

//----------------------------------------------------------------
// OnShow()
//----------------------------------------------------------------
void PlotSpectrum::OnShow(wxShowEvent&)
{
}

//----------------------------------------------------------------
// draw()
//----------------------------------------------------------------
void PlotSpectrum::draw(wxGraphicsContext* ctx, bool repaintDataOnly)
{
    m_rCtrl  = GetClientRect();

    // m_rGrid is coords of inner window we actually plot to.  We deflate it a bit
    // to leave room for axis labels.  We need to work this out every time we draw
    // as OnSize() may not be called before OnPaint(), for example when a new tab
    // is selected

    m_rGrid  = m_rCtrl;
    m_rGrid = m_rGrid.Deflate(PLOT_BORDER + (leftOffset_/2), (PLOT_BORDER + (bottomOffset_/2)));
    if (m_isFilled) m_rGrid.SetWidth(std::max(1, m_rGrid.GetWidth() - chartRoom_()));

    // black background

    wxBrush ltGraphBkgBrush = wxBrush(BLACK_COLOR);
    ctx->SetBrush(ltGraphBkgBrush);
    ctx->SetPen(wxPen(BLACK_COLOR, 0));
    ctx->DrawRectangle(PLOT_BORDER + leftOffset_, PLOT_BORDER + bottomOffset_, m_rGrid.GetWidth(), m_rGrid.GetHeight());

    m_newdata = false;

    if (m_isBandFilled)
    {
        wxRect data(PLOT_BORDER + leftOffset_, PLOT_BORDER + bottomOffset_, m_rGrid.GetWidth(), m_rGrid.GetHeight());
        drawPassbandArea_(ctx, m_rxFreq, (float)m_rGrid.GetWidth()/(MAX_F_HZ-MIN_F_HZ), data);
    }

    updateLevels_();
    if (!m_isFilled) drawLine_(ctx);
    else drawFilled_(ctx);

    // and finally draw Graticule
    drawGraticuleFast(ctx, repaintDataOnly);
    if (m_isFilled && !repaintDataOnly) drawSnrMeter_(ctx);
}

void PlotSpectrum::setColor(int color)
{
    if (color != m_snrScheme)
    {
        m_snrScheme = color;
        m_snrColors = waterfallColors(color);
        Refresh();
    }
}

//----------------------------------------------------------------
// drawSnrMeter_(): the SNR now, above the waterfall's chart of it
//----------------------------------------------------------------
void PlotSpectrum::drawSnrMeter_(wxGraphicsContext* ctx)
{
    constexpr int LOWEST = -15;
    constexpr int HIGHEST = 30;
    constexpr int BAR_DIP = 14;
    constexpr double DIMMED = 0.25;

    int top = PLOT_BORDER + bottomOffset_;
    int height = m_rGrid.GetHeight();
    int right = PLOT_BORDER + leftOffset_ + m_rGrid.GetWidth() + chartRoom_();
    int bar = FromDIP(BAR_DIP);
    int left = right - bar - FromDIP(4);
    auto toY = [&](float snrDb) { return top + (HIGHEST - std::clamp(snrDb, (float)LOWEST, (float)HIGHEST)) / (HIGHEST - LOWEST) * height; };

    // (A row of the display at a time: the colours change smoothly.)
    ctx->SetPen(*wxTRANSPARENT_PEN);
    for (int y = 0; y < height; y++)
    {
        wxColour colour = snrColour(m_snrColors, HIGHEST - (y + 0.5f) / height * (HIGHEST - LOWEST));
        if (!m_snrDb) colour.Set(colour.Red() * DIMMED, colour.Green() * DIMMED, colour.Blue() * DIMMED);
        ctx->SetBrush(wxBrush(colour));
        ctx->DrawRectangle(left, top + y, bar, 1);
    }

    // As many labels as there's room for
    int text_w = 0;
    int text_h = 0;
    ctx->SetFont(ctx->CreateFont(GetFont(), GetForegroundColour()));
    GetTextExtent("+30", &text_w, &text_h);
    int stepDb = height * 15 / (HIGHEST - LOWEST) > text_h ? 15 : 45;
    wxGraphicsPath ticks = ctx->CreatePath();
    for (int snrDb = LOWEST; snrDb <= HIGHEST; snrDb += stepDb)
    {
        wxString label = snrDb > 0 ? wxString::Format("+%d", snrDb) : wxString::Format("%d", snrDb);
        GetTextExtent(label, &text_w, &text_h);
        double y = toY((float)snrDb);
        ticks.MoveToPoint(left - FromDIP(6), y);
        ticks.AddLineToPoint(left - FromDIP(2), y);
        ctx->DrawText(label, left - FromDIP(9) - text_w, y - text_h / 2);
    }
    ctx->SetPen(wxPen(labelColour_(), 1));
    ctx->StrokePath(ticks);
    GetTextExtent("SNR", &text_w, &text_h);
    ctx->DrawText("SNR", right - text_w, (top - YBOTTOM_TEXT_OFFSET * 2 - text_h) / 2);

    if (m_snrDb)
    {
        double y = toY(*m_snrDb);
        int half = FromDIP(1);
        ctx->SetPen(*wxTRANSPARENT_PEN);
        ctx->SetBrush(wxBrush(BLACK_COLOR));
        ctx->DrawRectangle(left - 3 * half, y - 2 * half, bar + 6 * half, 4 * half + 1);
        ctx->SetBrush(*wxWHITE_BRUSH);
        ctx->DrawRectangle(left - 3 * half, y - half, bar + 6 * half, 2 * half + 1);
    }
}

//----------------------------------------------------------------
// updateLevels_(): averages the levels as set, within the range shown
//----------------------------------------------------------------
void PlotSpectrum::updateLevels_()
{
    m_average.add(m_magdB, m_n_magdB, m_numSampleAveraging, m_levels);
    for (float& level : m_levels)
    {
        level = std::clamp(level, m_min_mag_db, m_max_mag_db);
    }
}

//----------------------------------------------------------------
// drawLine_(): a plain line (the equalizers')
//----------------------------------------------------------------
void PlotSpectrum::drawLine_(wxGraphicsContext* ctx)
{
    int   x, y, prev_x, index;
    float index_to_px, mag_dB_to_py;

    wxPen pen;
    pen.SetColour(DARK_GREEN_COLOR);
    pen.SetWidth(1);
    ctx->SetPen(pen);

    index_to_px = (float)m_rGrid.GetWidth()/m_n_magdB;
    mag_dB_to_py = (float)m_rGrid.GetHeight()/(m_max_mag_db - m_min_mag_db);

    prev_x = PLOT_BORDER + leftOffset_;

    auto freq_hz_to_px = (float)m_rGrid.GetWidth()/(MAX_F_HZ-MIN_F_HZ);

    wxGraphicsPath path = ctx->CreatePath();
    for(index = 0; index < m_n_magdB; index++)
    {
        x = index*index_to_px;
        y = -(m_levels[index] - m_max_mag_db) * mag_dB_to_py;

        x += PLOT_BORDER + leftOffset_;
        y += PLOT_BORDER + bottomOffset_;

        // Measure the spacing from the last point drawn rather than the previous bin: bins
        // can be closer together than HZ_GRANULARITY, and then on a wide enough plot no
        // bin was ever far enough from the one before it and the trace disappeared.
        if (index && (int)abs(x - prev_x) >= (int)(HZ_GRANULARITY*freq_hz_to_px))
        {
            path.AddLineToPoint(x, y);
            prev_x = x;
        }
        if (!index)
        {
            path.MoveToPoint(x, y);
            prev_x = x;
        }
    }
    ctx->StrokePath(path);
}

//----------------------------------------------------------------
// drawFilled_(): faintly filled in, below where the levels have recently
// peaked
//----------------------------------------------------------------
void PlotSpectrum::drawFilled_(wxGraphicsContext* ctx)
{
    if (m_n_magdB < 2 || m_rGrid.GetWidth() <= 0 || m_rGrid.GetHeight() <= 0) return;

    // By the clock, as resizing the window etc. redraws it too.
    auto now = std::chrono::steady_clock::now();
    float fall = PEAK_FALL_DB_PER_SEC * std::chrono::duration<float>(now - m_peaksUpdated).count();
    m_peaksUpdated = now;
    m_peaks.resize(m_n_magdB, m_min_mag_db);
    for (int index = 0; index < m_n_magdB; index++)
    {
        // (The levels shown may have changed since.)
        m_peaks[index] = std::clamp(m_peaks[index] - fall, m_levels[index], m_max_mag_db);
    }

    double left = PLOT_BORDER + leftOffset_;
    double top = PLOT_BORDER + bottomOffset_;
    double right = left + m_rGrid.GetWidth();
    double bottom = top + m_rGrid.GetHeight();
    double pxPerBin = (double)m_rGrid.GetWidth() / m_n_magdB;
    double pxPerDb = (double)m_rGrid.GetHeight() / (m_max_mag_db - m_min_mag_db);

    auto trace = [&](std::vector<float> const& levels) {
        wxGraphicsPath path = ctx->CreatePath();
        path.MoveToPoint(left, top + (m_max_mag_db - levels[0]) * pxPerDb);
        for (int index = 1; index < m_n_magdB; index++)
        {
            path.AddLineToPoint(left + index * pxPerBin, top + (m_max_mag_db - levels[index]) * pxPerDb);
        }
        path.AddLineToPoint(right, top + (m_max_mag_db - levels.back()) * pxPerDb);
        return path;
    };

    wxGraphicsPath line = trace(m_levels);
    wxGraphicsPath area = trace(m_levels);
    area.AddLineToPoint(right, bottom);
    area.AddLineToPoint(left, bottom);
    area.CloseSubpath();

    // (Faint: the colours are the waterfall's.)
    ctx->SetBrush(wxBrush(wxColour(150, 180, 215, 40)));
    ctx->SetPen(*wxTRANSPARENT_PEN);
    ctx->FillPath(area);

    ctx->SetPen(wxPen(wxColour(150, 170, 190, 130), 1));
    ctx->StrokePath(trace(m_peaks));

    ctx->SetPen(wxPen(wxColour(240, 246, 255), 1));
    ctx->StrokePath(line);
}

void PlotSpectrum::setFilled()
{
    m_isFilled = true;
    updateOffsets_();
}

void PlotSpectrum::setScale(bool autoScale, int shiftDb, int rangeDb, float secs)
{
    WaterfallScale band = waterfallScaleFor(MAX_F_HZ, m_n_magdB, MAX_F_HZ);
    if (IsBlankedWaterfallRow(m_magdB, band.firstBin, band.lastBin, (float)MIN_MAG_DB))
    {
        m_scale.restart();
    }
    else
    {
        // (Also while it's off, for it to be right as soon as it's on.)
        m_scale.update(m_magdB, band.firstBin, band.lastBin, secs, rangeDb);
    }

    setLines(autoScale ? m_scale.topDb() : -(float)shiftDb, rangeDb);
}

void PlotSpectrum::setLines(float highestDb, int rangeDb)
{
    float halfRow = (float)rangeDb / (SPECTRUM_LINES - 1) / 2;
    m_highestDb = highestDb;
    m_max_mag_db = highestDb + halfRow;
    m_min_mag_db = highestDb - (float)rangeDb - halfRow;
}

float PlotSpectrum::magStepDb_() const
{
    if (!m_isFilled) return STEP_MAG_DB;
    return (m_max_mag_db - m_min_mag_db) / SPECTRUM_LINES;
}

float PlotSpectrum::firstMagDb_() const
{
    return !m_isFilled ? m_min_mag_db : m_min_mag_db + magStepDb_() / 2;
}

//-------------------------------------------------------------------------
// drawGraticuleLines_()
//-------------------------------------------------------------------------
void PlotSpectrum::drawGraticuleLines_(wxGraphicsContext* ctx)
{
    int      x, y;
    float    f, mag, freq_hz_to_px, mag_dB_to_py;

    wxBrush ltGraphBkgBrush;
    wxColour foregroundColor = labelColour_();
    ltGraphBkgBrush.SetStyle(wxBRUSHSTYLE_TRANSPARENT);
    ltGraphBkgBrush.SetColour(foregroundColor);
    ctx->SetBrush(ltGraphBkgBrush);

    freq_hz_to_px = (float)m_rGrid.GetWidth()/(MAX_F_HZ-MIN_F_HZ);
    mag_dB_to_py = (float)m_rGrid.GetHeight()/(m_max_mag_db - m_min_mag_db);

    // upper LH coords of plot area are (PLOT_BORDER + leftOffset_, PLOT_BORDER)
    // lower RH coords of plot area are (PLOT_BORDER + leftOffset_ + m_rGrid.GetWidth(), 
    //                                   PLOT_BORDER + m_rGrid.GetHeight())

    // Vertical gridlines

    ctx->SetPen(m_penGrid);
    for(f=STEP_F_HZ; f<MAX_F_HZ; f+=STEP_F_HZ) {
        x = f*freq_hz_to_px;
        x += PLOT_BORDER + leftOffset_;
        ctx->StrokeLine(x, m_rGrid.GetHeight() + PLOT_BORDER + bottomOffset_, x, PLOT_BORDER + bottomOffset_);
    }

    ctx->SetPen(wxPen(foregroundColor, 1));
    for(f=STEP_MINOR_F_HZ; f<MAX_F_HZ; f+=STEP_MINOR_F_HZ)
    {
        x = f*freq_hz_to_px;
        x += PLOT_BORDER + leftOffset_;
        int tickLen = (fmodf(f, (float)STEP_F_HZ) < 1.0f) ? YBOTTOM_TEXT_OFFSET * 2 : YBOTTOM_TEXT_OFFSET;
        ctx->StrokeLine(x, PLOT_BORDER + bottomOffset_, x, PLOT_BORDER + bottomOffset_ - tickLen);
    }

    // Horizontal gridlines

    ctx->SetPen(m_penGrid);
    for(mag=firstMagDb_(); mag<=m_max_mag_db; mag+=magStepDb_()) {
        y = -(mag - m_max_mag_db) * mag_dB_to_py;
        y += PLOT_BORDER + bottomOffset_;
        ctx->StrokeLine(PLOT_BORDER + leftOffset_, y,
                (m_rGrid.GetWidth() + PLOT_BORDER + leftOffset_), y);
    }
}

//-------------------------------------------------------------------------
// drawGraticuleLabels_()
//-------------------------------------------------------------------------
void PlotSpectrum::drawGraticuleLabels_(wxGraphicsContext* ctx)
{
    int      x, y, text_w, text_h;
    char     buf[STR_LENGTH];
    float    f, mag, freq_hz_to_px, mag_dB_to_py;

    wxGraphicsFont tmpFont = ctx->CreateFont(GetFont(), GetForegroundColour());
    ctx->SetFont(tmpFont);

    freq_hz_to_px = (float)m_rGrid.GetWidth()/(MAX_F_HZ-MIN_F_HZ);
    mag_dB_to_py = (float)m_rGrid.GetHeight()/(m_max_mag_db - m_min_mag_db);

    // Check if small screen size means text will overlap

    int textXStep = STEP_F_HZ*freq_hz_to_px;
    int textYStep = magStepDb_()*mag_dB_to_py;
    // (The widest label: the top one, or the lowest, with its minus sign.)
    snprintf(buf, STR_LENGTH, "%.1fk", (m_centredLabels ? (float)STEP_F_HZ - CENTRE_F_HZ : (float)MAX_F_HZ - STEP_F_HZ)/1000.0f);
    GetTextExtent(buf, &text_w, &text_h);
    int overlappedX = (text_w > textXStep);
    int overlappedY = (text_h > textYStep);

    if (!overlappedX)
    {
        for(f=STEP_F_HZ; f<MAX_F_HZ; f+=STEP_F_HZ) {
            x = f*freq_hz_to_px;
            x += PLOT_BORDER + leftOffset_;

            if (m_centredLabels && f == CENTRE_F_HZ)
            {
                // (The centre itself needs no units.)
                snprintf(buf, STR_LENGTH, "0");
            }
            else
            {
                snprintf(buf, STR_LENGTH, "%.1fk", (m_centredLabels ? f - CENTRE_F_HZ : f)/1000.0f);
            }
            GetTextExtent(buf, &text_w, &text_h);
            ctx->DrawText(buf, x - text_w/2, (PLOT_BORDER + bottomOffset_ - YBOTTOM_TEXT_OFFSET * 2 - text_h) / 2);
        }
    }

    if (!overlappedY)
    {
        for(mag=firstMagDb_(); mag<=m_max_mag_db; mag+=magStepDb_()) {
            y = -(mag - m_max_mag_db) * mag_dB_to_py;
            y += PLOT_BORDER + bottomOffset_;

            snprintf(buf, STR_LENGTH, "%3.0fdB", mag);
            GetTextExtent(buf, &text_w, &text_h);
            ctx->DrawText(buf, PLOT_BORDER + leftOffset_ - text_w - XLEFT_TEXT_OFFSET, y - text_h / 2);
        }
    }
}

//-------------------------------------------------------------------------
// drawGraticuleFast()
//-------------------------------------------------------------------------
void PlotSpectrum::drawGraticuleFast(wxGraphicsContext* ctx, bool repaintDataOnly)
{
    float    freq_hz_to_px;

#if wxCHECK_VERSION(3,2,0)
    // The gridlines and ticks only change when the control's size, colors or magnitude
    // range do, but drawing them was most of the time spent drawing the spectrum (the
    // dashed gridlines especially). So they're rendered once into a transparent bitmap
    // that's then drawn over the spectrum on every repaint. The axis labels are drawn
    // directly instead: on Windows, GDI+ antialiases text in a transparent bitmap against
    // black and makes the edge pixels opaque, so dark text came out looking bold.
    GraticuleKey key;
    key.size = GetClientSize();
    // Logical to physical pixels: 2 on a Retina Mac, but always 1 on Windows, where window
    // sizes are already in physical pixels (GetDPIScaleFactor() would make the bitmap twice
    // too big there, and it'd be drawn at half size).
    key.scale = GetContentScaleFactor();
    key.lineColour = labelColour_();
    key.minMagDb = m_min_mag_db;
    key.maxMagDb = m_max_mag_db;
    key.leftOffset = leftOffset_;
    key.bottomOffset = bottomOffset_;
    key.filled = m_isFilled;
    if (graticuleBitmap_.IsNull() || !(key == graticuleKey_))
    {
        graticuleBitmap_ = wxGraphicsBitmap();
        if (key.size.GetWidth() > 0 && key.size.GetHeight() > 0)
        {
            wxBitmap bitmap;
            bitmap.CreateWithDIPSize(key.size, key.scale, 32);
            bitmap.UseAlpha();
            {
                wxMemoryDC dc(bitmap);
                wxGraphicsContext* bitmapCtx = wxGraphicsContext::Create(dc);
                if (bitmapCtx != nullptr)
                {
                    bitmapCtx->SetCompositionMode(wxCOMPOSITION_CLEAR);
                    bitmapCtx->DrawRectangle(0, 0, key.size.GetWidth(), key.size.GetHeight());
                    bitmapCtx->SetCompositionMode(wxCOMPOSITION_OVER);
                    drawGraticuleLines_(bitmapCtx);
                    delete bitmapCtx;
                }
            }
            graticuleBitmap_ = ctx->CreateBitmap(bitmap);
        }
        graticuleKey_ = key;
    }
    if (!graticuleBitmap_.IsNull())
    {
        ctx->DrawBitmap(graticuleBitmap_, 0, 0, key.size.GetWidth(), key.size.GetHeight());
    }
#else
    // Older wxWidgets can't create a bitmap with an alpha channel to cache the graticule
    // in, so draw it directly every time.
    drawGraticuleLines_(ctx);
#endif // wxCHECK_VERSION(3,2,0)

    // Outside the plot area, the paint buffer is only cleared when the whole control is
    // repainted, so only draw the labels then (drawing them again on top of themselves
    // would thicken their antialiased edges).
    if (!repaintDataOnly)
    {
        drawGraticuleLabels_(ctx);
    }

    freq_hz_to_px = (float)m_rGrid.GetWidth()/(MAX_F_HZ-MIN_F_HZ);

    wxRect data(PLOT_BORDER + leftOffset_, PLOT_BORDER + bottomOffset_, m_rGrid.GetWidth(), m_rGrid.GetHeight());
    drawPassband_(ctx, m_rxFreq, freq_hz_to_px, data, !m_isBandFilled);
    if (data.Contains(pointer_) && !m_levels.empty())
    {
        auto bin = (std::size_t)(pointer_.x - data.x) * m_levels.size() / data.width;
        drawReadout_(ctx, freq_hz_to_px, data, m_centredLabels ? CENTRE_F_HZ : 0,
            wxString::Format("%.0f dB", m_levels[std::min(bin, m_levels.size() - 1)]));
    }

    // The tuning indicator: where the modem is tuned, ">>>" or "<<<" when the
    // signal is mistuned, and the rx frequency in red.
    if (!repaintDataOnly)
    {
        if (m_rxFreq != 0.0) {
            drawTuningIndicator_(ctx, m_rxFreq, freq_hz_to_px, PLOT_BORDER + leftOffset_);
        }
    }
}

// Dragged up or down, the spectrum goes along with the pointer.
void PlotSpectrum::OnMouseLeftDown(wxMouseEvent& event)
{
    int top = PLOT_BORDER + bottomOffset_;
    int y = event.GetPosition().y;
    if (!canDragLevel || !canDragLevel() || !m_highestDb || y < top || y > top + m_rGrid.GetHeight()) return;

    m_pressedY = y;
    if (!HasCapture()) CaptureMouse();
}

void PlotSpectrum::OnMouseMove(wxMouseEvent& event)
{
    constexpr int DRAG_DIP = 4; // less is a click

    if (m_pressedY && !canDragLevel()) endDrag_();
    if (m_pressedY)
    {
        int y = event.GetPosition().y;
        if (!m_isDragging && std::abs(y - *m_pressedY) >= FromDIP(DRAG_DIP))
        {
            m_isDragging = true;
            m_pressedY = y;
            m_dragFromDb = *m_highestDb;
            SetCursor(wxCursor(wxCURSOR_SIZENS));
        }
        if (m_isDragging && m_rGrid.GetHeight() > 0)
        {
            float dbPerPx = (m_max_mag_db - m_min_mag_db) / m_rGrid.GetHeight();
            float highestDb = m_dragFromDb + (y - *m_pressedY) * dbPerPx;
            onLevelDragged(std::clamp(-(int)std::lround(highestDb), SPECTRUM_MIN_SHIFT, SPECTRUM_MAX_SHIFT));
        }
    }
    PlotPanel::OnMouseMove(event);
}

void PlotSpectrum::OnMouseLeftUp(wxMouseEvent& event)
{
    endDrag_();
    PlotPanel::OnMouseLeftUp(event);
}

void PlotSpectrum::endDrag_()
{
    m_pressedY.reset();
    if (m_isDragging)
    {
        m_isDragging = false;
        SetCursor(wxNullCursor);
    }
    if (HasCapture()) ReleaseMouse();
}

//-------------------------------------------------------------------------
// OnDoubleClickCommon()
//-------------------------------------------------------------------------
void PlotSpectrum::OnDoubleClickCommon(wxMouseEvent& event)
{
    m_mouseDown = true;
    wxClientDC dc(this);

    wxPoint pt(event.GetLogicalPosition(dc));

    // map x coord to edges of actual plot
    pt.x -= PLOT_BORDER + leftOffset_;
    pt.y -= PLOT_BORDER;

    // valid click if inside of plot
    if ((pt.x >= 0) && (pt.x <= m_rGrid.GetWidth()) && (pt.y >=0) && m_clickTune) {
        float freq_hz_to_px = (float)m_rGrid.GetWidth()/(MAX_F_HZ-MIN_F_HZ);
        int clickFreq = (int)((float)pt.x/freq_hz_to_px);
        clickFreq -= clickFreq % 10;

        // see PlotWaterfall::OnMouseDown()

        clickTune(clickFreq);
    }
}

//-------------------------------------------------------------------------
// OnLeftMouseDown()
//-------------------------------------------------------------------------
void PlotSpectrum::OnMouseLeftDoubleClick(wxMouseEvent& event)
{
    OnDoubleClickCommon(event);
}

//-------------------------------------------------------------------------
// OnRightMouseDown()
//-------------------------------------------------------------------------
void PlotSpectrum::OnMouseRightDoubleClick(wxMouseEvent& event)
{
    OnDoubleClickCommon(event);
}

//-------------------------------------------------------------------------
// OnMouseWheelMoved()
//-------------------------------------------------------------------------
void PlotSpectrum::OnMouseWheelMoved(wxMouseEvent& event)
{
    float currRxFreq = FDMDV_FCENTRE - g_RxFreqOffsetHz.load(std::memory_order_relaxed);
    float direction = 1.0;
    if (event.GetWheelRotation() < 0)
    {
        direction = -1.0;
    }
    
    currRxFreq += direction * 10;
    if (currRxFreq < MIN_F_HZ)
    {
        currRxFreq = MIN_F_HZ;
    }
    else if (currRxFreq > MAX_F_HZ)
    {
        currRxFreq = MAX_F_HZ;
    }
    clickTune(currRxFreq);
}

//-------------------------------------------------------------------------
// OnKeyDown()
//-------------------------------------------------------------------------
void PlotSpectrum::OnKeyDown(wxKeyEvent& event)
{
    float currRxFreq = FDMDV_FCENTRE - g_RxFreqOffsetHz.load(std::memory_order_relaxed);
    float direction = 0;
    
    switch (event.GetKeyCode())
    {
        case WXK_DOWN:
            direction = -1.0;
            break;
        case WXK_UP:
            direction = 1.0;
            break;
    }
    
    if (direction)
    {
        currRxFreq += direction * 10;
        if (currRxFreq < MIN_F_HZ)
        {
            currRxFreq = MIN_F_HZ;
        }
        else if (currRxFreq > MAX_F_HZ)
        {
            currRxFreq = MAX_F_HZ;
        }
        clickTune(currRxFreq);
    }
}

//-------------------------------------------------------------------------
// OnMouseMiddleDown()
//-------------------------------------------------------------------------
void PlotSpectrum::OnMouseMiddleDown(wxMouseEvent&)
{
    clickTune(FDMDV_FCENTRE);
}

void PlotSpectrum::setCentredLabels(bool centred)
{
    if (centred != m_centredLabels)
    {
        m_centredLabels = centred;
        Refresh();
    }
}

void PlotSpectrum::refreshData()
{
    // Force redraw of entire control if not using RADE. This is determined
    // by rxFreq == 0. We need to do this so that the frequency indicators
    // redraw properly.
    /*if (m_rxFreq == 0)
    {
        int screenX = PLOT_BORDER + leftOffset_;
        int screenY = PLOT_BORDER;
        RefreshRect(wxRect(screenX, screenY, m_rGrid.GetWidth(), m_rGrid.GetHeight()), false);
    }
    else*/
    {
        Refresh();
    }
}

bool PlotSpectrum::repaintAll_(wxPaintEvent&)
{       
    wxRect plotRegion(
        PLOT_BORDER + leftOffset_,
        PLOT_BORDER,
        m_rGrid.GetWidth(),
        m_rGrid.GetHeight());
    wxRegionIterator upd(GetUpdateRegion());
    while (upd)
    {   
        wxRect rect(upd.GetRect());
        if (!plotRegion.Contains(rect))
        {
            return true;
        }
        upd++;
    }
    return false;
}
