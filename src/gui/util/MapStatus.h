//==========================================================================
// Name:            MapStatus.h
// Purpose:         What the operator says on the HamDV map besides the mode.
// Created:         December 31, 2026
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

#ifndef MAP_STATUS_H
#define MAP_STATUS_H

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>

// The normal state (TRX), would like a call (CQ, for 10 minutes at most), would
// like to join the conversation (BK, for 3 minutes at most or until
// transmitting), or only listening (RX, until transmitting). It only keeps
// track: the time and what the station does are passed in, and what to send
// comes out.
class MapStatus
{
public:
    enum class Kind { TRX, CQ, BK, RX };
    using Clock = std::chrono::steady_clock;

    struct Station
    {
        std::string mode;        // (another one ends a CQ or a BK)
        int64_t frequencyHz = 0;
        bool isTransmitting = false;
        bool isConnected = false; // to the radio, not to the map
    };

    Kind kind() const { return shown_; } // as clicked
    Kind sent() const { return sent_; }

    // To the next one. It's sent once there's been no other click for a
    // moment, for going past one not to show it on the map.
    void click(Clock::time_point now)
    {
        switch (shown_)
        {
            case Kind::TRX: shown_ = Kind::CQ; break;
            case Kind::CQ: shown_ = station_.isTransmitting ? Kind::RX : Kind::BK; break;
            case Kind::BK: shown_ = Kind::RX; break;
            case Kind::RX: shown_ = Kind::TRX; break;
        }
        mode_ = station_.mode;
        frequencyHz_ = station_.frequencyHz;
        settlesAt_ = now + SETTLING;
    }

    // Returns what to send, if anything's changed. To be called several times a second.
    std::optional<Kind> update(Clock::time_point now, Station const& station)
    {
        station_ = station;
        bool isOver = false;
        if (lasts_(shown_) > std::chrono::minutes(0))
        {
            isOver = !station.isConnected || station.mode != mode_ ||
                std::llabs(station.frequencyHz - frequencyHz_) > MOST_MOVE_HZ ||
                (sent_ == shown_ && now >= endsAt_);
        }
        if (shown_ == Kind::BK || shown_ == Kind::RX)
        {
            isOver = isOver || station.isTransmitting;
        }
        if (isOver)
        {
            shown_ = Kind::TRX;
            settlesAt_ = now;
        }

        if (shown_ == sent_ || now < settlesAt_) return std::nullopt;
        sent_ = shown_;
        endsAt_ = now + lasts_(sent_);
        return sent_;
    }

    // Of a CQ or a BK, rounded up.
    int minutesLeft(Clock::time_point now) const
    {
        if (sent_ != shown_) return (int)lasts_(shown_).count();
        auto left = std::chrono::duration_cast<std::chrono::seconds>(endsAt_ - now).count();
        return left <= 0 ? 0 : (int)((left + 59) / 60);
    }

    static const char* name(Kind kind)
    {
        return kind == Kind::CQ ? "cq" : kind == Kind::BK ? "bk" : kind == Kind::RX ? "rx" : "trx";
    }

private:
    static constexpr std::chrono::milliseconds SETTLING{1500};
    static constexpr int64_t MOST_MOVE_HZ = 1000;

    // (0 is for as long as wanted.)
    static constexpr std::chrono::minutes lasts_(Kind kind)
    {
        return std::chrono::minutes(kind == Kind::CQ ? 10 : kind == Kind::BK ? 3 : 0);
    }

    Kind shown_ = Kind::TRX;
    Kind sent_ = Kind::TRX;
    Clock::time_point settlesAt_;
    Clock::time_point endsAt_;
    std::string mode_;
    int64_t frequencyHz_ = 0;
    Station station_;
};

#endif // MAP_STATUS_H
