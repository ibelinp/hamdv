//==========================================================================
// Name:            plot_spectrum.h
// Purpose:         Defines a spectrum plot derived from plot class.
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
#ifndef __FDMDV2_PLOT_SPECTRUM__
#define __FDMDV2_PLOT_SPECTRUM__

#include <optional>
#include <wx/graphics.h>

#include <chrono>
#include <functional>
#include <vector>

#include "waterfall_colors.h"
#include "plot.h"
#include "../../defines.h"
#include "spectrum_scale.h"

//-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=--=-=-=-=
// Class Waterfall
//-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=--=-=-=-=
class PlotSpectrum : public PlotPanel
{
    public:
    PlotSpectrum(wxWindow* parent, float *magdB, int n_magdB, 
                 float min_mag_db=MIN_MAG_DB, float max_mag_db=MAX_MAG_DB, bool clickTune=true);
        ~PlotSpectrum();
        void setRxFreq(float rxFreq) { m_rxFreq = rxFreq; }
        void setFreqScale(int n_magdB) { m_n_magdB = n_magdB; }

        // Fills the spectrum in, for the main window's. It's a plain line until
        // this is called.
        void setFilled();

        // What the meter beside it shows, in dB, or nothing while there's no
        // signal. (Once it's filled.)
        void setSnr(std::optional<float> snrDb) { m_snrDb = snrDb; }
        std::optional<float> snr() const { return m_snrDb; }

        // Whether the band the mode takes up is a coloured area, or has a line
        // at both ends as on the waterfall.
        void setBandFilled(bool isFilled) { m_isBandFilled = isFilled; }

        // Shows levels from rangeDb below the highest line to that line, and
        // a little more on both sides.
        void setLines(float highestDb, int rangeDb);

        // Which levels to show (see spectrum_scale.h), on receiving a new
        // spectrum every secs seconds: shiftDb is where autoScale is off.
        void setScale(bool autoScale, int shiftDb, int rangeDb, float secs);

        // The shift that setScale() chooses by itself, or shiftDb if it hasn't yet.
        int autoShiftDbOr(int shiftDb) const { return m_scale.shiftDbOr(shiftDb); }

        // Called with the shiftDb for setScale() that keeps the spectrum under
        // the mouse pointer, while it's dragged up or down. That only works
        // while canDragLevel().
        std::function<void(int)> onLevelDragged;
        std::function<bool()> canDragLevel;

        // The waterfall's colours, for the SNR's meter.
        void setColor(int color);

        void setNumAveraging(int n) { m_numSampleAveraging = n; }

        // Label frequencies from the centre of the passband (-1.5k..+1.5k)
        // rather than across it (0..3k): with centre frequencies shown.
        void setCentredLabels(bool centred);
        virtual void refreshData() override;

    protected:
        void        OnSize(wxSizeEvent& event) override;
        void        OnShow(wxShowEvent& event) override;
        void        drawGraticuleFast(wxGraphicsContext* ctx, bool repaintDataOnly);
        void        drawGraticuleLines_(wxGraphicsContext* ctx);
        void        drawGraticuleLabels_(wxGraphicsContext* ctx);
        void        draw(wxGraphicsContext* ctx, bool repaintDataOnly = false) override;
        void        OnMouseLeftDown(wxMouseEvent& event) override;
        void        OnMouseLeftUp(wxMouseEvent& event);
        void        OnMouseMove(wxMouseEvent& event);
        void        OnMouseLeftDoubleClick(wxMouseEvent& event);
        void        OnMouseRightDoubleClick(wxMouseEvent& event);
        void        OnMouseWheelMoved(wxMouseEvent& event) override;
        void        OnMouseMiddleDown(wxMouseEvent& event);
        void        OnKeyDown(wxKeyEvent& event);

   private:
        static constexpr float PEAK_FALL_DB_PER_SEC = 6.0f;

        void        endDrag_();
        void        updateLevels_();
        void        drawLine_(wxGraphicsContext* ctx);
        void        drawFilled_(wxGraphicsContext* ctx);
        float       magStepDb_() const;
        float       firstMagDb_() const; // the lowest gridline
        void        updateOffsets_();
        void        drawSnrMeter_(wxGraphicsContext* ctx);

        bool        m_isFilled = false;
        bool        m_isBandFilled = false;
        std::optional<float> m_snrDb;
        int         m_snrScheme = WATERFALL_DEFAULT_SCHEME;
        WaterfallColors m_snrColors = waterfallColors(WATERFALL_DEFAULT_SCHEME);
        SpectrumScale m_scale;
        SpectrumAverage m_average;
        std::vector<float> m_levels;
        std::vector<float> m_peaks;
        std::chrono::steady_clock::time_point m_peaksUpdated;
        std::optional<float> m_highestDb; // as in setLines()
        std::optional<int> m_pressedY; // while the button's down
        bool        m_isDragging = false;
        float       m_dragFromDb = 0;
        float       m_rxFreq;
        float       m_max_mag_db;
        float       m_min_mag_db;
        float      *m_magdB;
        int         m_n_magdB;  
        bool        m_clickTune;
        int         m_numSampleAveraging;
        int         leftOffset_;
        bool        m_centredLabels = false;
        int         bottomOffset_;

#if wxCHECK_VERSION(3,2,0)
        // The graticule's gridlines and ticks rendered once into a transparent bitmap,
        // and what they were rendered for; see drawGraticuleFast().
        struct GraticuleKey
        {
            wxSize size;
            double scale = 0;
            wxColour lineColour;
            float minMagDb = 0;
            float maxMagDb = 0;
            int leftOffset = 0;
            int bottomOffset = 0;
            bool filled = false;

            bool operator==(const GraticuleKey& other) const
            {
                return size == other.size && scale == other.scale && lineColour == other.lineColour &&
                    minMagDb == other.minMagDb && maxMagDb == other.maxMagDb &&
                    leftOffset == other.leftOffset && bottomOffset == other.bottomOffset && filled == other.filled;
            }
        };
        GraticuleKey graticuleKey_;
        wxGraphicsBitmap graticuleBitmap_;
#endif // wxCHECK_VERSION(3,2,0)

        void        OnDoubleClickCommon(wxMouseEvent& event);

        virtual bool repaintAll_(wxPaintEvent& evt) override;
        
        DECLARE_EVENT_TABLE()
};

#endif //__FDMDV2_PLOT_SPECTRUM__
