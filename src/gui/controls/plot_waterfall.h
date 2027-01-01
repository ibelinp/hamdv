//==========================================================================
// Name:            plot_waterfall.h
// Purpose:         Defines a waterfall plot derivative of plot.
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
#ifndef __FDMDV2_PLOT_WATERFALL__
#define __FDMDV2_PLOT_WATERFALL__

#include <chrono>
#include <deque>
#include <optional>
#include <vector>
#include <wx/graphics.h>

#include "plot.h"
#include "../../defines.h"
#include "spectrum_scale.h"
#include "waterfall_colors.h"
#include "waterfall_levels.h"
#include "waterfall_pacer.h"
#include "waterfall_spectrum.h"

#if defined(__APPLE__)
struct WaterfallCanvas;
#endif // defined(__APPLE__)

//-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=--=-=-=-=
// Class PlotWaterfall
//
// @class $(Name)
// @author $(User)
// @date $(Date)
// @file $(CurrentFileName).$(CurrentFileExt)
// @brief
//
//-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=--=-=-=-=
class PlotWaterfall : public PlotPanel
{
    public:
        PlotWaterfall(wxWindow* parent, float *magdB, bool graticule, int colour);
        ~PlotWaterfall();

        // Moves the waterfall along by the time passed since the last call.
        // The more often it's called, the more smoothly it moves.
        void advance();
        void advance(float secs);
        void setGreyscale(bool greyscale) { m_greyscale = greyscale; }
        void setRxFreq(float rxFreq) {
            bool zeroTransition = 
                (rxFreq != 0 && m_rxFreq == 0) ||
                (rxFreq == 0 && m_rxFreq != 0);

            m_rxFreq = rxFreq; 
            if (zeroTransition)
            {
                // Trigger a full redraw when going to/from RADE mode 
                // to make sure frequency indicator renders properly.
                Refresh();
            }
        }
        void setFs(int fs) { m_modem_stats_max_f_hz = fs/2; }
        void setColor(int color);

        // The received audio (at WaterfallSpectrum::SAMPLES_PER_SEC) to show next.
        void addSamples(const short* samples, int numSamples) { m_spectrum.addSamples(samples, numSamples); }

        // The SNR in dB, charted beside the waterfall at the same speed, or
        // nothing while there's no signal: that leaves a gap.
        void setSnr(std::optional<float> snrDb) { m_snrDb = snrDb; }

        // A callsign just received: it's written beside the passband, and moves
        // along with the waterfall.
        void addCallsign(wxString const& callsign, int snrDb);

        // Whether it's not on the waterfall, or about to leave it.
        bool needsCallsign(wxString const& callsign) const;

        // For automated testing: those to be seen, the newest first.
        std::vector<wxString> callsigns() const;

        // For automated testing: how many of the waterfall's rows have an SNR.
        int numSnrRows() const;

        // From 0 to 100 (see waterfallRangeDb()).
        void setContrast(int contrast) { m_contrast = contrast; }

        // The spectrum's range in dB, which makes the colours' range wider or
        // narrower along with it.
        void setSpectrumRange(int rangeDb) { m_spectrumRangeDb = rangeDb; }

        // How many spectrums the spectrum averages (see SPECTRUM_AVERAGES).
        void setNumAveraging(int numSpectrums) { m_spectrum.setNumAveraging(numSpectrums); }

        // The level in dB that the darkest colour stands for, or none to choose
        // it by the noise.
        void setDarkestDb(std::optional<float> darkestDb) { m_darkestDb = darkestDb; }

        // The one chosen by the noise, if there's been any audio.
        std::optional<float> autoDarkestDb() const
        {
            return m_levels.hasLevels() ? std::optional<float>(m_levels.darkestDb(rangeDb_())) : std::nullopt;
        }

        // Label frequencies from the centre of the passband (-1.5k..+1.5k)
        // rather than across it (0..3k): with centre frequencies shown.
        void setCentredLabels(bool centred);

        virtual void refreshData() override;
        
    protected:
        void        OnSize(wxSizeEvent& event) override;
        void        OnShow(wxShowEvent& event) override;
        void        drawGraticule(wxGraphicsContext* ctx);
        void        draw(wxGraphicsContext* gc, bool repaintDataOnly = false) override;
        std::optional<float> dragDbPerPx_(int y) const override;
        void        OnMouseLeftDoubleClick(wxMouseEvent& event);
        void        OnMouseRightDoubleClick(wxMouseEvent& event);
        void        OnMouseMiddleDown(wxMouseEvent& event);
        void        OnMouseWheelMoved(wxMouseEvent& event) override;
        void        OnKeyDown(wxKeyEvent& event);

        virtual bool repaintAll_(wxPaintEvent& evt) override;

    private:
        float rangeDb_() const { return waterfallRangeDb(m_contrast) * (float)m_spectrumRangeDb / (float)SPECTRUM_DEFAULT_RANGE; }

        float*      m_magDb;
        std::chrono::steady_clock::time_point m_lastAdvance;
        WaterfallPacer m_pacer;
        float       m_rxFreq;
        bool        m_graticule;
        WaterfallLevels m_levels;
        std::optional<float> m_darkestDb;
        int         m_contrast;
        int         m_spectrumRangeDb = SPECTRUM_DEFAULT_RANGE;
        int         m_colour;
        WaterfallColors m_colors;
        int         m_modem_stats_max_f_hz;
        WaterfallSpectrum m_spectrum;
        std::vector<std::vector<float>> m_rows;

        int m_imgHeight;
        int m_imgWidth;
        
        int      leftOffset_;

        // One "block" of the waterfall: numRows rows of the display's own pixels, at
        // the bottom of the image. New rows go into the first block, above the ones it
        // has, until it's full and another is started.
        //
        // gfxBitmap is a renderer-native bitmap of those rows, only made again when
        // there are more of them. Compositing a wxBitmap instead is what we're avoiding
        // here: on macOS wxGraphicsContext::DrawBitmap(wxBitmap) wraps it in a freshly
        // allocated NSImage every call (wxBitmapRefData::GetImage() caches nothing) and
        // draws through -[NSImage drawInRect:], whereas the wxGraphicsBitmap overload goes
        // straight to CGContextDrawImage. At one call per
        // block on screen, that wrapper was the bulk of the paint.
        struct WaterfallSlice
        {
            int numRows;
            wxImage image;
            wxGraphicsBitmap gfxBitmap;
        };
        std::deque<WaterfallSlice> waterfallSlices_;
        double slicesScale_ = 0; // display pixels to a logical one
        wxSize slicesSize_; // the waterfall's, in logical ones
        void addRows_(const wxImage& block);

        struct CallsignLabel
        {
            wxString text;
            wxString snr;
            int numRows;    // that have come since
            int lowX;       // the passband's edges at the time, from the waterfall's left
            int highX;
        };
        std::deque<CallsignLabel> m_callsigns; // the newest first
        void drawCallsigns_(wxGraphicsContext* ctx, wxRect const& data);

        std::optional<float> m_snrDb;
        std::deque<std::optional<float>> m_snrRows; // the newest first, as high as the waterfall's

#if defined(__APPLE__)
        // On macOS the blocks go into one image instead (see plot_waterfall_osx.mm), and
        // each paint draws just that. With one image per block, CoreGraphics converted
        // every block to its own pixel format again on every frame (allocating, clearing
        // and converting a buffer for each one), which was most of the GUI thread's time
        // while receiving.
        WaterfallCanvas* canvas_;
#endif // defined(__APPLE__)

        // Graticule labels only move when the control is resized, but drawGraticule() runs
        // on every frame. Measuring them there is not cheap -- wxWindowMac::DoGetTextExtent
        // builds and destroys a whole wxGraphicsContext per call -- so the laid out text is
        // cached and rebuilt only when the geometry changes.
        struct GraticuleLabel
        {
            wxString text;
            int x;
            int y;
        };
        std::vector<GraticuleLabel> freqLabels_;
        std::vector<GraticuleLabel> timeLabels_;
        bool graticuleLabelsValid_;
        bool m_centredLabels = false;

        void        OnDoubleClickCommon(wxMouseEvent& event);

        void cleanupSlices_();
        void rebuildGraticuleLabels_();

        // The axis labels and ticks only change with the control's size, colours or
        // pixel density, but laying out and rendering their text on every frame was a
        // large part of the paint. All of it sits in the top and left margins, where
        // there's nothing underneath but the background, so those margins are rendered
        // once into opaque bitmaps that each paint just copies. (A transparent overlay
        // of the whole control was tried first, but alpha blending it every frame cost
        // far more on macOS than it saved.) The few grid lines crossing the waterfall
        // and the RX tuning markers are still drawn live.
        wxGraphicsBitmap graticuleTop_;
        wxGraphicsBitmap graticuleLeft_;
        double graticuleBitmapScale_;
        bool graticuleBitmapValid_;

        void rebuildGraticuleBitmaps_(wxGraphicsContext* ctx);
        void drawStaticGraticule_(wxGraphicsContext* ctx, const wxGraphicsFont& font);
        void drawDataGridlines_(wxGraphicsContext* ctx);
        wxRect snrChart_() const;
        void drawSnrChart_(wxGraphicsContext* ctx);
        void OnSysColourChanged(wxSysColourChangedEvent& event);

        DECLARE_EVENT_TABLE()
};

#endif //__FDMDV2_PLOT_WATERFALL__
