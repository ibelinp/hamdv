//==========================================================================
// Name:            plot_waterfall.cpp
// Purpose:         Implements a waterfall plot derivative of plot.
// Created:         June 22, 2012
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
#include <array>
#include <atomic>
#include <cmath>
#include <memory>

#include <wx/wx.h>
#include "os/os_interface.h"

#include "defines.h"
#include "plot_waterfall.h"
#include "snr_colors.h"
#include "waterfall_row.h"
#include "waterfall_scale.h"

#if defined(__APPLE__)
wxGraphicsBitmap CreateWaterfallBitmapInWindowColorSpace(wxGraphicsContext* gc, wxWindow* window, const wxImage& image);
WaterfallCanvas* CreateWaterfallCanvas(wxWindow* window, int width, int height);
void DestroyWaterfallCanvas(WaterfallCanvas* canvas);
bool WaterfallCanvasHasSize(const WaterfallCanvas* canvas, int width, int height);
void WaterfallCanvasPushBlock(WaterfallCanvas* canvas, const wxImage& block);
wxGraphicsBitmap WaterfallCanvasGetBitmap(WaterfallCanvas* canvas, wxGraphicsContext* gc);
#endif // defined(__APPLE__)

// Tweak accordingly
#define Y_PER_SECOND (30) 

constexpr int SLICE_ROWS = 64;

constexpr int STR_LENGTH = 15;

extern std::atomic<float> g_RxFreqOffsetHz;
void clickTune(float frequency); // callback to pass new click freq

// What the chart beside the waterfall shows, in dB.
constexpr float SNR_CHART_MIN = -15;
constexpr float SNR_CHART_MAX = 20;

BEGIN_EVENT_TABLE(PlotWaterfall, PlotPanel)
    EVT_PAINT           (PlotWaterfall::OnPaint)
    EVT_MOTION          (PlotWaterfall::OnMouseMove)
    EVT_LEFT_DCLICK     (PlotWaterfall::OnMouseLeftDoubleClick)
    EVT_LEFT_UP         (PlotWaterfall::OnMouseLeftUp)
    EVT_RIGHT_DCLICK    (PlotWaterfall::OnMouseRightDoubleClick)
    EVT_MIDDLE_DOWN     (PlotWaterfall::OnMouseMiddleDown)
    EVT_MOUSEWHEEL      (PlotWaterfall::OnMouseWheelMoved)
    EVT_SIZE            (PlotWaterfall::OnSize)
    EVT_SHOW            (PlotWaterfall::OnShow)
    EVT_KEY_DOWN        (PlotWaterfall::OnKeyDown)
    EVT_SYS_COLOUR_CHANGED(PlotWaterfall::OnSysColourChanged)
END_EVENT_TABLE()

//-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=--=-=-=-=
// Class WaterfallPlot
//
// @class   WaterfallPlot
// @author  David Witten
// @date    $(Date)
// @file    $(CurrentFileName).$(CurrentFileExt)
// @brief
//
//-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=--=-=-=-=
PlotWaterfall::PlotWaterfall(wxWindow* parent, float* magDb, bool graticule, int colour): PlotPanel(parent)
{
    WXWIDGETS_SET_LAYOUT_DIRECTION;
    
    m_magDb         = magDb;
    m_graticule     = graticule;
    m_colour        = colour;
    hasReadout_     = true;
    m_colors        = waterfallColors(colour);
    m_imgHeight     = 0;
    m_imgWidth      = 0;
    m_Bufsz         = GetMaxClientSize();
    m_newdata       = false;
    m_firstPass     = true;
    m_rxFreq = 0;
    m_line_color    = 0;
    m_modem_stats_max_f_hz = MODEM_STATS_MAX_F_HZ;
#if defined(__APPLE__)
    canvas_ = nullptr;
#endif // defined(__APPLE__)
    leftOffset_ = 0;
    graticuleLabelsValid_ = false;
    graticuleBitmapScale_ = 0;
    graticuleBitmapValid_ = false;

    SetLabelSize(10.0);

    m_contrast = WATERFALL_DEFAULT_CONTRAST;
    sync_ = false;
}

// When the window size gets set we can work outthe size of the window
// we plot in and allocate a bit map of the correct size
void PlotWaterfall::OnSize(wxSizeEvent& event) 
{
    // resize bit map
    m_rCtrl  = GetClientRect();

    // As much room for labels as the spectrum has, for the two to line up.
    int text_h = 0;
    GetTextExtent(PLOT_WIDEST_LABEL, &leftOffset_, &text_h);

    // m_rGrid is coords of inner window we actually plot to.  We deflate it a bit
    // to leave room for axis labels.

    m_rGrid  = m_rCtrl;
    m_rGrid = m_rGrid.Deflate(PLOT_BORDER + (leftOffset_/2), (PLOT_BORDER + (YBOTTOM_OFFSET/2)));
    m_rGrid.SetWidth(std::max(1, m_rGrid.GetWidth() - chartRoom_()));

    // we want a bit map the size of m_rGrid

    m_imgHeight = std::max(1,m_rGrid.GetHeight());
    m_imgWidth = std::max(1,m_rGrid.GetWidth());

    // (advance() starts afresh if the size is still another one by then: the
    // window changes its size for a moment when the mode changes.)

    // Label positions depend on the geometry we just recalculated.
    graticuleLabelsValid_ = false;
    graticuleBitmapValid_ = false;

    event.Skip();
}

//----------------------------------------------------------------
// OnShow()
//----------------------------------------------------------------
void PlotWaterfall::OnShow(wxShowEvent&)
{
}

//----------------------------------------------------------------
// ~PlotWaterfall()
//----------------------------------------------------------------
PlotWaterfall::~PlotWaterfall()
{
    cleanupSlices_();
}

void PlotWaterfall::setColor(int color)
{
    if (color != m_colour)
    {
        m_colour = color;
        m_colors = waterfallColors(color);
    }
}

bool PlotWaterfall::repaintAll_(wxPaintEvent&)
{
    wxRect waterfallRegion(PLOT_BORDER + leftOffset_, PLOT_BORDER + YBOTTOM_OFFSET, m_imgWidth, m_imgHeight);
    wxRegionIterator upd(GetUpdateRegion());
    while (upd)
    {   
        wxRect rect(upd.GetRect());
        if (!waterfallRegion.Contains(rect))
        {
            return true;
        }       
        upd++;
    }
    return false;
}               
    
void PlotWaterfall::setCentredLabels(bool centred)
{
    if (centred != m_centredLabels)
    {
        m_centredLabels = centred;
        // The frequency labels are drawn into the cached graticule bitmap
        // (drawStaticGraticule_()), so that has to be redrawn too.
        graticuleLabelsValid_ = false;
        graticuleBitmapValid_ = false;
        Refresh();
    }
}

void PlotWaterfall::refreshData()
{
    // Force redraw of entire control if not using RADE. This is determined
    // by rxFreq == 0. We need to do this so that the frequency indicators
    // redraw properly.
    if (m_rxFreq == 0)
    {
        int screenX = PLOT_BORDER + leftOffset_;
        int screenY = PLOT_BORDER + YBOTTOM_OFFSET;
        RefreshRect(wxRect(screenX, screenY, m_imgWidth, m_imgHeight), false);
    }
    else
    {
        Refresh();
    }   
}

//-------------------------------------------------------------------------
// cropImage()
//
// Stands in for wxImage::GetSubImage(), which offsets the image's alpha pointer
// even when it's null (i.e. the image has no alpha) -- undefined behaviour that
// UBSan reports. The rectangle is clamped to the image.
//-------------------------------------------------------------------------
static wxImage cropImage(const wxImage& src, wxRect rect)
{
    rect.Intersect(wxRect(0, 0, src.GetWidth(), src.GetHeight()));
    int width = std::max(1, rect.GetWidth());
    int height = std::max(1, rect.GetHeight());

    wxImage dst(width, height, true);
    if (rect.IsEmpty())
    {
        return dst;
    }

    const unsigned char* srcData = src.GetData();
    unsigned char* dstData = dst.GetData();
    for (int y = 0; y < height; y++)
    {
        memcpy(dstData + y * width * 3, srcData + ((rect.GetTop() + y) * src.GetWidth() + rect.GetLeft()) * 3, width * 3);
    }

    if (src.HasAlpha())
    {
        dst.SetAlpha();
        const unsigned char* srcAlpha = src.GetAlpha();
        unsigned char* dstAlpha = dst.GetAlpha();
        for (int y = 0; y < height; y++)
        {
            memcpy(dstAlpha + y * width, srcAlpha + (rect.GetTop() + y) * src.GetWidth() + rect.GetLeft(), width);
        }
    }

    return dst;
}

//----------------------------------------------------------------
// draw()
//----------------------------------------------------------------
void PlotWaterfall::draw(wxGraphicsContext* gc, bool repaintDataOnly)
{
    m_rCtrl  = GetClientRect();

    // m_rGrid is coords of inner window we actually plot to.  We deflate it a bit
    // to leave room for axis labels.

    m_rGrid = m_rCtrl;
    m_rGrid = m_rGrid.Deflate(PLOT_BORDER + (leftOffset_/2), (PLOT_BORDER + (YBOTTOM_OFFSET/2)));
    m_rGrid.SetWidth(std::max(1, m_rGrid.GetWidth() - chartRoom_()));

    // we want a bit map the size of m_rGrid
    wxBrush ltGraphBkgBrush = wxBrush(BLACK_COLOR);
    
    double yOffset = 0;
#if defined(__APPLE__)
    if (canvas_ != nullptr)
    {
        wxGraphicsBitmap bitmap = WaterfallCanvasGetBitmap(canvas_, gc);
        if (!bitmap.IsNull())
        {
            // The canvas is opaque, so copy it rather than blending it over what's
            // underneath: CoreGraphics then does a straight memory copy.
            gc->SetCompositionMode(wxCOMPOSITION_SOURCE);
            gc->DrawBitmap(bitmap, PLOT_BORDER + leftOffset_, PLOT_BORDER + YBOTTOM_OFFSET, m_imgWidth, m_imgHeight);
            gc->SetCompositionMode(wxCOMPOSITION_OVER);
            yOffset = m_imgHeight;
        }
    }
#endif // defined(__APPLE__)
    if (!waterfallSlices_.empty())
    {
        // (The last block can reach below the waterfall.)
        gc->PushState();
        gc->Clip(PLOT_BORDER + leftOffset_, PLOT_BORDER + YBOTTOM_OFFSET, m_imgWidth, m_imgHeight);
        for (auto& slice : waterfallSlices_)
        {
            if (slice.gfxBitmap.IsNull())
            {
                wxImage rows = cropImage(slice.image, wxRect(0, SLICE_ROWS - slice.numRows, slice.image.GetWidth(), slice.numRows));
#if defined(__APPLE__)
                slice.gfxBitmap = CreateWaterfallBitmapInWindowColorSpace(gc, this, rows);
#else
                slice.gfxBitmap = gc->CreateBitmapFromImage(rows);
#endif // defined(__APPLE__)
            }
            double height = slice.numRows / slicesScale_;
            gc->DrawBitmap(slice.gfxBitmap, PLOT_BORDER + leftOffset_, yOffset + PLOT_BORDER + YBOTTOM_OFFSET, m_imgWidth, height);
            yOffset += height;
        }
        gc->PopState();
    }

    if (yOffset < m_imgHeight)
    {
        // Reset waterfall to black
        wxBrush ltGraphBkgBrush = wxBrush(BLACK_COLOR);
        gc->SetBrush(ltGraphBkgBrush);
        gc->SetPen(wxPen(BLACK_COLOR, 0));
        gc->DrawRectangle(PLOT_BORDER + leftOffset_, PLOT_BORDER + YBOTTOM_OFFSET + yOffset, m_imgWidth, m_imgHeight - yOffset); 
    }

    if (!repaintDataOnly)
    {
        drawGraticule(gc);
        drawSnrChart_(gc);
    }
}

//-------------------------------------------------------------------------
// rebuildGraticuleLabels_()
//
// Lays out the axis labels and caches where each one goes. Only the control's
// geometry decides that, so this runs on resize rather than on every frame --
// GetTextExtent() is expensive enough (wxWindowMac::DoGetTextExtent builds and
// tears down a wxGraphicsContext per call) to be worth keeping out of the
// per-frame path.
//-------------------------------------------------------------------------
void PlotWaterfall::rebuildGraticuleLabels_()
{
    int   text_w, text_h;
    char  buf[STR_LENGTH];
    float f, time;

    freqLabels_.clear();
    timeLabels_.clear();

    float freq_hz_to_px = (float)m_imgWidth/(MAX_F_HZ-MIN_F_HZ);

    // Check if small screen size means text will overlap
    int textXStep = STEP_F_HZ * freq_hz_to_px;
    // (The widest label: the top one, or the lowest, with its minus sign.)
    snprintf(buf, STR_LENGTH, "%.1fk", (m_centredLabels ? (float)STEP_F_HZ - CENTRE_F_HZ : (float)MAX_F_HZ - STEP_F_HZ)/1000.0f);
    GetTextExtent(buf, &text_w, &text_h);
    bool overlappedX = (text_w > textXStep);

    if (!overlappedX)
    {
        for(f=STEP_F_HZ; f<MAX_F_HZ; f+=STEP_F_HZ)
        {
            int x = f*freq_hz_to_px;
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
            freqLabels_.push_back({
                wxString(buf),
                x - text_w/2,
                (PLOT_BORDER + YBOTTOM_OFFSET / 2 - text_h) / 2 });
        }
    }

    // Pick the coarsest Y label interval that still shows at least 4 labels
    static const int labelStepPresets[] = {5, 2, 1};
    int labelSecs = labelStepPresets[2]; // default finest
    for (int preset : labelStepPresets)
    {
        if (m_imgHeight / (preset * Y_PER_SECOND) >= 4)
        {
            labelSecs = preset;
            break;
        }
    }

    int dataY0   = PLOT_BORDER + YBOTTOM_OFFSET;
    int dataYEnd = dataY0 + m_imgHeight;
    for(int y = dataY0, t = 0; y < dataYEnd; t++, y += Y_PER_SECOND)
    {
        time = (float)t;
        if ((int)(time + 0.5f) % labelSecs != 0) continue;

        snprintf(buf, STR_LENGTH, "%3.0fs", time);
        GetTextExtent(buf, &text_w, &text_h);
        timeLabels_.push_back({
            wxString(buf),
            PLOT_BORDER + leftOffset_ - text_w - XLEFT_TEXT_OFFSET,
            y - text_h / 2 });
    }

    graticuleLabelsValid_ = true;
}

//-------------------------------------------------------------------------
// OnSysColourChanged()
//-------------------------------------------------------------------------
void PlotWaterfall::OnSysColourChanged(wxSysColourChangedEvent& event)
{
    // The cached graticule uses the system text colour (e.g. light/dark mode).
    graticuleBitmapValid_ = false;
    Refresh();
    event.Skip();
}

//-------------------------------------------------------------------------
// rebuildGraticuleBitmaps_()
//-------------------------------------------------------------------------
void PlotWaterfall::rebuildGraticuleBitmaps_(wxGraphicsContext* ctx)
{
    double scale = GetContentScaleFactor();
    wxSize size = GetClientSize();
    size.SetWidth(std::max(1, size.GetWidth()));
    size.SetHeight(std::max(1, size.GetHeight()));

    // Render the whole graticule once, on the same background OnPaint() clears to
    // and at the display's pixel density, then keep just the margins.
    // (CreateScaled() rather than CreateWithDIPSize(), which needs wxWidgets 3.1.6+.)
    wxBitmap bitmap;
    bitmap.CreateScaled(size.GetWidth(), size.GetHeight(), wxBITMAP_SCREEN_DEPTH, scale);
    {
        wxMemoryDC dc(bitmap);
        dc.SetBackground(wxBrush(marginColour_()));
        dc.Clear();

        // Create the label font from the window's context: CreateFont() sizes it for its
        // own context's DPI, and on Windows a memory DC's is the default 96 rather than
        // the window's, which drew the labels too small on scaled displays.
        std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
        drawStaticGraticule_(gc.get(), ctx->CreateFont(GetFont(), GetForegroundColour()));
    }
    wxImage image = bitmap.ConvertToImage();

    int dataX0 = PLOT_BORDER + leftOffset_;
    int dataY0 = PLOT_BORDER + YBOTTOM_OFFSET;
    auto toPixels = [&](int v, int limit) { return std::clamp((int)std::lround(v * scale), 1, limit); };
    int topHeightPx = toPixels(dataY0, image.GetHeight());
    wxImage top = cropImage(image, wxRect(0, 0, image.GetWidth(), topHeightPx));
    wxImage left = cropImage(image, wxRect(
        0, topHeightPx,
        toPixels(dataX0, image.GetWidth()), std::max(1, image.GetHeight() - topHeightPx)));

#if defined(__APPLE__)
    graticuleTop_ = CreateWaterfallBitmapInWindowColorSpace(ctx, this, top);
    graticuleLeft_ = CreateWaterfallBitmapInWindowColorSpace(ctx, this, left);
#else
    graticuleTop_ = ctx->CreateBitmapFromImage(top);
    graticuleLeft_ = ctx->CreateBitmapFromImage(left);
#endif // defined(__APPLE__)

    graticuleBitmapScale_ = scale;
    graticuleBitmapValid_ = true;
}

//-------------------------------------------------------------------------
// drawGraticule()
//-------------------------------------------------------------------------
void PlotWaterfall::drawGraticule(wxGraphicsContext* ctx)
{
    // The scale changes when the window moves to a display with a different density.
    if (!graticuleBitmapValid_ || graticuleBitmapScale_ != GetContentScaleFactor())
    {
        rebuildGraticuleBitmaps_(ctx);
    }

    wxSize size = GetClientSize();
    int dataX0 = PLOT_BORDER + leftOffset_;
    int dataY0 = PLOT_BORDER + YBOTTOM_OFFSET;
    ctx->DrawBitmap(graticuleTop_, 0, 0, size.GetWidth(), dataY0);
    ctx->DrawBitmap(graticuleLeft_, 0, dataY0, dataX0, std::max(1, size.GetHeight() - dataY0));

    drawDataGridlines_(ctx);

    float freq_hz_to_px = (float)m_imgWidth/(MAX_F_HZ-MIN_F_HZ);
    if (m_rxFreq != 0.0) {
        drawTuningIndicator_(ctx, m_rxFreq, freq_hz_to_px, dataX0);
    }
}

//-------------------------------------------------------------------------
// drawDataGridlines_()
//
// The parts of drawStaticGraticule_() that lie over the waterfall itself, which
// changes every frame. Clipped to the waterfall so the margins keep their cached
// pixels exactly.
//-------------------------------------------------------------------------
void PlotWaterfall::drawDataGridlines_(wxGraphicsContext* ctx)
{
    int dataX0   = PLOT_BORDER + leftOffset_;
    int dataY0   = PLOT_BORDER + YBOTTOM_OFFSET;
    int dataYEnd = dataY0 + m_imgHeight;
    float freq_hz_to_px = (float)m_imgWidth/(MAX_F_HZ-MIN_F_HZ);
    wxColour foregroundColor = labelColour_();

    ctx->PushState();
    ctx->Clip(dataX0, dataY0, m_imgWidth, m_imgHeight);

    // Major vertical gridlines and the Y axis ticks share a pen, so stroke them as one path.
    wxGraphicsPath path = ctx->CreatePath();
    if (m_graticule)
    {
        for (float f = STEP_F_HZ; f < MAX_F_HZ; f += STEP_F_HZ)
        {
            int x = f*freq_hz_to_px + dataX0;
            path.MoveToPoint(x, m_imgHeight + PLOT_BORDER);
            path.AddLineToPoint(x, PLOT_BORDER);
        }
    }
    float time = 0;
    for (int y = dataY0; y < dataYEnd; time += 1.0f, y += Y_PER_SECOND)
    {
        bool isMajor = (fmodf(time, (float)WATERFALL_SECS_STEP) < 0.5f);
        path.MoveToPoint(dataX0, y);
        path.AddLineToPoint(dataX0 + (isMajor ? 8 : 4), y);
    }
    ctx->SetPen(wxPen(foregroundColor, 1));
    ctx->StrokePath(path);

    // Horizontal gridlines at 5s intervals (graticule mode only). Stroked separately
    // so each starts its dash pattern afresh, as before.
    if (m_graticule)
    {
        ctx->SetPen(m_penGrid);
        for (int y = dataY0; y < dataYEnd; y += Y_PER_SECOND * WATERFALL_SECS_STEP)
        {
            ctx->StrokeLine(dataX0, y, m_rGrid.GetWidth() + dataX0, y);
        }
    }

    wxRect data(dataX0, dataY0, m_imgWidth, m_imgHeight);
    drawPassband_(ctx, m_rxFreq, freq_hz_to_px, data);
    drawCallsigns_(ctx, data);
    drawReadout_(ctx, freq_hz_to_px, data, m_centredLabels ? CENTRE_F_HZ : 0,
        wxString::Format(_("%.1f s ago"), (float)(pointer_.y - dataY0) / Y_PER_SECOND));

    ctx->PopState();
}

//-------------------------------------------------------------------------
// addCallsign()
//-------------------------------------------------------------------------
void PlotWaterfall::addCallsign(wxString const& callsign, int snrDb)
{
    float freqHzToPx = (float)m_imgWidth / (MAX_F_HZ - MIN_F_HZ);
    auto [low, high] = passbandEdges_(m_rxFreq, freqHzToPx, wxRect(0, 0, m_imgWidth, m_imgHeight));
    m_callsigns.push_front({ callsign, wxString::Format("%d dB", snrDb), 0, low, high });
}

bool PlotWaterfall::needsCallsign(wxString const& callsign) const
{
    constexpr double LEAVING = 0.85; // of the way down

    auto found = std::find_if(m_callsigns.begin(), m_callsigns.end(), [&](auto const& label) { return label.text == callsign; });
    return found == m_callsigns.end() || found->numRows > LEAVING * m_imgHeight * slicesScale_;
}

std::vector<wxString> PlotWaterfall::callsigns() const
{
    std::vector<wxString> result;
    for (auto const& callsign : m_callsigns) result.push_back(callsign.text);
    return result;
}

//-------------------------------------------------------------------------
// drawCallsigns_()
//-------------------------------------------------------------------------
void PlotWaterfall::drawCallsigns_(wxGraphicsContext* ctx, wxRect const& data)
{
    constexpr int GAP_DIP = 6;
    constexpr int PADDING_DIP = 4;
    constexpr int CORNER_DIP = 3;
    constexpr int BACKGROUND_ALPHA = 170;

    if (m_callsigns.empty() || slicesScale_ <= 0) return;

    wxGraphicsFont callsignFont = ctx->CreateFont(GetFont().Bold(), *wxWHITE);
    wxGraphicsFont snrFont = ctx->CreateFont(GetFont(), wxColour(190, 200, 210));
    ctx->SetPen(*wxTRANSPARENT_PEN);
    ctx->SetBrush(wxBrush(wxColour(0, 0, 0, BACKGROUND_ALPHA)));

    double below = data.y;
    for (auto const& callsign : m_callsigns)
    {
        double textWidth = 0, textHeight = 0, snrWidth = 0;
        ctx->SetFont(snrFont);
        ctx->GetTextExtent(callsign.snr, &snrWidth, &textHeight);
        ctx->SetFont(callsignFont);
        ctx->GetTextExtent(callsign.text, &textWidth, &textHeight);
        double width = textWidth + snrWidth + 3 * FromDIP(PADDING_DIP);

        // Right of the signal, or else left of it, or else (for the widest
        // modes) over its right end.
        double left = callsign.highX + FromDIP(GAP_DIP);
        if (left + width > data.width) left = callsign.lowX - FromDIP(GAP_DIP) - width;
        if (left < 0) left = std::max(0.0, std::min(callsign.highX, data.width) - FromDIP(GAP_DIP) - width);
        left += data.x;

        // (Not over a newer one.)
        double top = std::max(below, data.y + callsign.numRows / slicesScale_);
        below = top + textHeight;

        ctx->DrawRoundedRectangle(left, top, width, textHeight, FromDIP(CORNER_DIP));
        ctx->DrawText(callsign.text, left + FromDIP(PADDING_DIP), top);
        ctx->SetFont(snrFont);
        ctx->DrawText(callsign.snr, left + 2 * FromDIP(PADDING_DIP) + textWidth, top);
    }
}

//-------------------------------------------------------------------------
// drawSnrChart_(): the SNR beside the waterfall, on the same time scale
//-------------------------------------------------------------------------
wxRect PlotWaterfall::snrChart_() const
{
    return wxRect(PLOT_BORDER + leftOffset_ + m_imgWidth + FromDIP(CHART_GAP_DIP), PLOT_BORDER + YBOTTOM_OFFSET,
        FromDIP(CHART_WIDTH_DIP), m_imgHeight);
}

int PlotWaterfall::numSnrRows() const
{
    return (int)std::count_if(m_snrRows.begin(), m_snrRows.end(), [](auto const& row) { return row.has_value(); });
}

void PlotWaterfall::drawSnrChart_(wxGraphicsContext* ctx)
{
    constexpr std::size_t NUM_COLORS = 10;

    wxRect chart = snrChart_();
    ctx->SetPen(*wxTRANSPARENT_PEN);
    ctx->SetBrush(wxBrush(BLACK_COLOR));
    ctx->DrawRectangle(chart.x, chart.y, chart.width, chart.height);

    // Every 5 dB, and 0 dB more clearly
    for (int snrDb = (int)SNR_CHART_MIN; snrDb <= (int)SNR_CHART_MAX; snrDb += 5)
    {
        double x = chart.x + (snrDb - SNR_CHART_MIN) / (SNR_CHART_MAX - SNR_CHART_MIN) * chart.width;
        ctx->SetPen(wxPen(wxColour(255, 255, 255, snrDb == 0 ? 90 : 30), 1));
        ctx->StrokeLine(x, chart.y, x, chart.y + chart.height);
    }
    if (slicesScale_ <= 0) return;

    auto toX = [&](float snrDb) {
        return chart.x + (std::clamp(snrDb, SNR_CHART_MIN, SNR_CHART_MAX) - SNR_CHART_MIN) / (SNR_CHART_MAX - SNR_CHART_MIN) * chart.width;
    };
    std::array<wxGraphicsPath, NUM_COLORS> lines;
    for (auto& line : lines) line = ctx->CreatePath();

    // A step at every change, which is far fewer than there are rows.
    for (std::size_t from = 0; from < m_snrRows.size(); )
    {
        std::size_t to = from + 1;
        while (to < m_snrRows.size() && m_snrRows[to] == m_snrRows[from]) to++;
        if (m_snrRows[from])
        {
            float level = (std::clamp(*m_snrRows[from], SNR_CHART_MIN, SNR_CHART_MAX) - SNR_CHART_MIN) / (SNR_CHART_MAX - SNR_CHART_MIN);
            auto& line = lines[std::min((std::size_t)(level * NUM_COLORS), NUM_COLORS - 1)];
            double x = toX(*m_snrRows[from]);
            line.MoveToPoint(x, chart.y + from / slicesScale_);
            line.AddLineToPoint(x, chart.y + to / slicesScale_);
            if (to < m_snrRows.size() && m_snrRows[to]) line.AddLineToPoint(toX(*m_snrRows[to]), chart.y + to / slicesScale_);
        }
        from = to;
    }

    ctx->PushState();
    ctx->Clip(chart.x, chart.y, chart.width, chart.height);
    for (std::size_t index = 0; index < lines.size(); index++)
    {
        ctx->SetPen(wxPen(snrColour(m_colors, SNR_CHART_MIN + (index + 0.5f) / NUM_COLORS * (SNR_CHART_MAX - SNR_CHART_MIN)), FromDIP(2)));
        ctx->StrokePath(lines[index]);
    }
    ctx->PopState();
}

//-------------------------------------------------------------------------
// drawStaticGraticule_()
//
// Everything in the graticule that doesn't move; the margins of it are cached
// (see graticuleTop_/graticuleLeft_) and drawDataGridlines_() redraws the rest.
//-------------------------------------------------------------------------
void PlotWaterfall::drawStaticGraticule_(wxGraphicsContext* ctx, const wxGraphicsFont& font)
{
    int      x, y;
    float    f, time, freq_hz_to_px;

    wxBrush ltGraphBkgBrush;
    wxColour foregroundColor = labelColour_();
    ltGraphBkgBrush.SetStyle(wxBRUSHSTYLE_TRANSPARENT);
    ltGraphBkgBrush.SetColour(foregroundColor);
    ctx->SetBrush(ltGraphBkgBrush);
    ctx->SetPen(wxPen(foregroundColor, 1));

    ctx->SetFont(font);

    if (!graticuleLabelsValid_)
    {
        rebuildGraticuleLabels_();
    }

    freq_hz_to_px = (float)m_imgWidth/(MAX_F_HZ-MIN_F_HZ);

    // upper LH coords of plot area are (PLOT_BORDER + leftOffset_, PLOT_BORDER)
    // lower RH coords of plot area are (PLOT_BORDER + leftOffset_ + m_rGrid.GetWidth(),
    //                                   PLOT_BORDER + m_rGrid.GetHeight())

    // Major Vertical gridlines
    for(f=STEP_F_HZ; f<MAX_F_HZ; f+=STEP_F_HZ)
    {
        x = f*freq_hz_to_px;
        x += PLOT_BORDER + leftOffset_;

        if (m_graticule)
            ctx->StrokeLine(x, m_imgHeight + PLOT_BORDER, x, PLOT_BORDER);
        else
            ctx->StrokeLine(x, PLOT_BORDER + YBOTTOM_OFFSET, x, PLOT_BORDER + YBOTTOM_OFFSET / 2);
    }

    for(f=STEP_MINOR_F_HZ; f<MAX_F_HZ; f+=STEP_MINOR_F_HZ)
    {
        x = f*freq_hz_to_px;
        x += PLOT_BORDER + leftOffset_;
        ctx->StrokeLine(x, PLOT_BORDER + YBOTTOM_OFFSET, x, PLOT_BORDER + YBOTTOM_OFFSET * 3 / 4);
    }

    // Frequency legend
    for (const auto& label : freqLabels_)
    {
        ctx->DrawText(label.text, label.x, label.y);
    }

    int dataY0   = PLOT_BORDER + YBOTTOM_OFFSET;
    int dataYEnd = dataY0 + m_imgHeight;

    // Horizontal gridlines at 5s intervals (graticule mode only)
    ctx->SetPen(m_penGrid);
    for(y = dataY0, time=0;
        y < dataYEnd;
        time += WATERFALL_SECS_STEP, y += Y_PER_SECOND * WATERFALL_SECS_STEP)
    {
        if (m_graticule)
            ctx->StrokeLine(PLOT_BORDER + leftOffset_, y,
                        (m_rGrid.GetWidth() + PLOT_BORDER + leftOffset_), y);
    }

    // Y axis ticks at 1s intervals
    ctx->SetPen(wxPen(foregroundColor, 1));
    for(y = dataY0, time=0;
        y < dataYEnd;
        time += 1.0f, y += Y_PER_SECOND)
    {
        bool isMajor = (fmodf(time, (float)WATERFALL_SECS_STEP) < 0.5f);
        ctx->StrokeLine(PLOT_BORDER + leftOffset_, y,
                        PLOT_BORDER + leftOffset_ + (isMajor ? 8 : 4), y);
    }

    // The SNR chart's
    wxRect chart = snrChart_();
    for (int snrDb : { (int)SNR_CHART_MIN, 0, (int)SNR_CHART_MAX })
    {
        int text_w, text_h;
        wxString label = snrDb > 0 ? wxString::Format("+%d", snrDb) : wxString::Format("%d", snrDb);
        GetTextExtent(label, &text_w, &text_h);
        x = chart.x + (int)((snrDb - SNR_CHART_MIN) / (SNR_CHART_MAX - SNR_CHART_MIN) * chart.width);
        ctx->StrokeLine(x, dataY0, x, PLOT_BORDER + YBOTTOM_OFFSET * 3 / 4);
        // (Within the chart's width, for the first not to reach the frequencies.)
        int left = std::clamp(x - text_w / 2, chart.x, std::max(chart.x, chart.x + chart.width - text_w));
        ctx->DrawText(label, left, PLOT_BORDER + YBOTTOM_OFFSET / 2 - text_h + 1);
    }
    // Its name, just before the first. (The frequencies' end at 2.5k, so there's room.)
    int name_w, name_h;
    wxString name = _("SNR");
    GetTextExtent(name, &name_w, &name_h);
    ctx->DrawText(name, chart.x - name_w - FromDIP(6), PLOT_BORDER + YBOTTOM_OFFSET / 2 - name_h + 1);

    // Y axis labels
    for (const auto& label : timeLabels_)
    {
        ctx->DrawText(label.text, label.x, label.y);
    }
}

//-------------------------------------------------------------------------
// advance()
//-------------------------------------------------------------------------
void PlotWaterfall::advance()
{
    constexpr float MOST_SECS = 0.25f; // e.g. after being stopped
    auto now = std::chrono::steady_clock::now();
    float secs = std::chrono::duration<float>(now - m_lastAdvance).count();
    m_lastAdvance = now;
    advance(std::min(secs, MOST_SECS));
}

void PlotWaterfall::advance(float secs)
{
    /*
      Design Notes:

      Each row of the display's pixels stands for the same length of audio (see
      WaterfallSpectrum), and rows are added at an even rate, whenever the audio
      for them came in (see WaterfallPacer).

      The same audio decides which levels the colours stand for. (m_magDb, the
      averaged spectrum the other displays use, doesn't change along with the
      rows: whenever the audio paused, they turned white.) m_magDb only tells
      when there's nothing to show.

    */
    if (m_imgWidth <= 0 || m_imgHeight <= 0) return; // (no size yet)

    // Rows are of the display's own pixels rather than logical ones, which would
    // get upscaled by the renderer on HiDPI displays (e.g. GTK3 under fractional
    // scaling, which renders at 2x). That left dark horizontal seams between
    // blocks, and was also ~40x slower than drawing them 1:1.
    double pixelScale = GetContentScaleFactor();
    int widthPx = std::max(1, (int)std::lround(m_imgWidth * pixelScale));
    float rowsPerSec = (float)(Y_PER_SECOND * pixelScale);
    wxSize size(m_imgWidth, m_imgHeight);
    if (slicesScale_ != pixelScale || slicesSize_ != size)
    {
        cleanupSlices_();
        slicesScale_ = pixelScale;
        slicesSize_ = size;
    }

    WaterfallScale scale = waterfallScaleFor(m_modem_stats_max_f_hz, MODEM_STATS_NSPEC, MAX_F_HZ);

    // A row with every bin sitting exactly at the display floor is the
    // synthetic "blanked" placeholder fed in during half-duplex TX (see
    // IsBlankedWaterfallRow()), not real spectrum data. Render it
    // as plain black. The averaged spectrum then climbs back from there, so
    // the noise level is worked out afresh too.
    int numRows;
    if (IsBlankedWaterfallRow(m_magDb, scale.firstBin, scale.lastBin, (float)MIN_MAG_DB))
    {
        m_levels.restart();
        m_spectrum.clear();
        m_rows.clear();
        numRows = m_pacer.advanceBlank(secs, rowsPerSec);
    }
    else
    {
        numRows = m_pacer.advance(secs, m_spectrum.numReady(rowsPerSec), rowsPerSec);
        m_spectrum.takeRows(numRows, rowsPerSec, widthPx, (float)MAX_F_HZ, m_rows);
        numRows = (int)m_rows.size();

        constexpr int NUM_LEVELS = WaterfallSpectrum::NUM_BINS - 1;
        WaterfallScale levelsScale = waterfallScaleFor(WaterfallSpectrum::SAMPLES_PER_SEC / 2, NUM_LEVELS, MAX_F_HZ);
        m_levels.update(m_spectrum.slowLevels().data(), levelsScale.firstBin, levelsScale.lastBin, secs);
    }
    if (numRows == 0) return;

    wxImage block(widthPx, numRows, true); // (black)
    unsigned char* out = block.GetData();
    float rangeDb = rangeDb_();
    float darkestDb = m_darkestDb.value_or(m_levels.darkestDb(rangeDb));
    for (auto row = m_rows.rbegin(); row != m_rows.rend(); ++row) // (The newest goes on top.)
    {
        for (float level : *row)
        {
            auto const& color = m_colors[waterfallIntensity(level, darkestDb, rangeDb)];
            out = std::copy(color.begin(), color.end(), out);
        }
    }
    addRows_(block);

    m_snrRows.insert(m_snrRows.begin(), (std::size_t)numRows, m_snrDb);
    m_snrRows.resize(std::min(m_snrRows.size(), (std::size_t)std::lround(m_imgHeight * pixelScale)));
    for (auto& callsign : m_callsigns) callsign.numRows += numRows;
    while (!m_callsigns.empty() && m_callsigns.back().numRows >= m_imgHeight * pixelScale) m_callsigns.pop_back();
    Refresh();
}

//-------------------------------------------------------------------------
// addRows_()
//-------------------------------------------------------------------------
void PlotWaterfall::addRows_(const wxImage& block)
{
#if defined(__APPLE__)
    int canvasWidth = block.GetWidth();
    int canvasHeight = std::max(1, (int)std::lround(m_imgHeight * slicesScale_));
    if (!WaterfallCanvasHasSize(canvas_, canvasWidth, canvasHeight))
    {
        cleanupSlices_();
        canvas_ = CreateWaterfallCanvas(this, canvasWidth, canvasHeight);
    }
    if (canvas_ != nullptr)
    {
        WaterfallCanvasPushBlock(canvas_, block);
        return;
    }
#endif // defined(__APPLE__)

    std::size_t rowBytes = (std::size_t)block.GetWidth() * 3;
    for (int row = block.GetHeight() - 1; row >= 0; row--)
    {
        if (waterfallSlices_.empty() || waterfallSlices_.front().numRows == SLICE_ROWS)
        {
            waterfallSlices_.push_front({ 0, wxImage(block.GetWidth(), SLICE_ROWS, false), wxGraphicsBitmap() });
        }
        WaterfallSlice& slice = waterfallSlices_.front();
        slice.numRows++;
        memcpy(slice.image.GetData() + (std::size_t)(SLICE_ROWS - slice.numRows) * rowBytes, block.GetData() + (std::size_t)row * rowBytes, rowBytes);
        slice.gfxBitmap = wxGraphicsBitmap();
    }

    // Only as many as it takes to fill the waterfall.
    int rowsAbove = waterfallSlices_.front().numRows + SLICE_ROWS * ((int)waterfallSlices_.size() - 2);
    while (waterfallSlices_.size() > 1 && rowsAbove >= m_imgHeight * slicesScale_)
    {
        waterfallSlices_.pop_back();
        rowsAbove -= SLICE_ROWS;
    }
}

// (Up is brighter, as it moves the spectrum up.)
std::optional<float> PlotWaterfall::dragDbPerPx_(int y) const
{
    constexpr float DB_PER_DIP = 0.25f;

    int top = PLOT_BORDER + YBOTTOM_OFFSET;
    if (y < top || y > top + m_imgHeight) return std::nullopt;
    return DB_PER_DIP / FromDIP(100) * 100;
}

//-------------------------------------------------------------------------
// OnDoubleClickCommon()
//-------------------------------------------------------------------------
void PlotWaterfall::OnDoubleClickCommon(wxMouseEvent& event)
{
    m_mouseDown = true;
    wxClientDC dc(this);

    wxPoint pt(event.GetLogicalPosition(dc));

    // map x coord to edges of actual plot
    pt.x -= PLOT_BORDER + leftOffset_;
    pt.y -= PLOT_BORDER;

    // valid click if inside of plot
    if ((pt.x >= 0) && (pt.x <= m_imgWidth) && (pt.y >=0)) 
    {
        float freq_hz_to_px = (float)m_imgWidth/(MAX_F_HZ-MIN_F_HZ);
        int clickFreq = (int)((float)pt.x/freq_hz_to_px);
        clickFreq -= clickFreq % 10;
        
        // communicate back to other threads
        clickTune(clickFreq);
    }
}

//-------------------------------------------------------------------------
// OnMouseWheelMoved()
//-------------------------------------------------------------------------
void PlotWaterfall::OnMouseWheelMoved(wxMouseEvent& event)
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
void PlotWaterfall::OnKeyDown(wxKeyEvent& event)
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
// OnMouseLeftDown()
//-------------------------------------------------------------------------
void PlotWaterfall::OnMouseLeftDoubleClick(wxMouseEvent& event)
{
    OnDoubleClickCommon(event);
}

//-------------------------------------------------------------------------
// OnMouseRightDown()
//-------------------------------------------------------------------------
void PlotWaterfall::OnMouseRightDoubleClick(wxMouseEvent& event)
{
    OnDoubleClickCommon(event);
}

//-------------------------------------------------------------------------
// OnMouseMiddleDown()
//-------------------------------------------------------------------------
void PlotWaterfall::OnMouseMiddleDown(wxMouseEvent&)
{
    clickTune(FDMDV_FCENTRE);
}

void PlotWaterfall::cleanupSlices_()
{
    m_snrRows.clear();
    m_callsigns.clear();
    waterfallSlices_.clear();
#if defined(__APPLE__)
    DestroyWaterfallCanvas(canvas_);
    canvas_ = nullptr;
#endif // defined(__APPLE__)
}
