//==========================================================================
// Name:            HamDVReporter.h
// Purpose:         Reports to the HamDV map.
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

#ifndef HAMDV_REPORTER_H
#define HAMDV_REPORTER_H

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "reporting/IReporter.h"

class SocketIoClient;
struct yyjson_val;

// Its server speaks FreeDV Reporter's protocol, with something of its own (see
// setStatus()). All it gets back is wouldLikeToJoin().
class HamDVReporter : public IReporter
{
public:
    HamDVReporter(std::string hostname, std::string callsign, std::string gridSquare, std::string software, bool isReceiveOnly, bool usesTls);
    ~HamDVReporter() override;

    // (Everything below is sent again each time it reconnects.)
    void connect();
    bool isConnected() const { return isConnected_.load(std::memory_order_acquire); }

    void freqChange(uint64_t frequency) override;
    void sidebandChange(Sideband sideband) override;
    void transmit(std::string mode, bool tx) override;
    void addReceiveRecord(std::string callsign, std::string mode, uint64_t frequency, signed char snr) override;
    void updateMessage(std::string const& message);
    void setStatus(std::string const& status); // see MapStatus

    // Callsigns of others on this frequency. Empty while not connected.
    std::vector<std::string> wouldLikeToJoin();

    void inAnalogMode(bool) override {}
    void send() override {}

private:
    std::string hostname_;
    std::string callsign_;
    std::string gridSquare_;
    std::string software_;
    bool isReceiveOnly_;
    bool usesTls_;

    std::mutex mutex_; // for the rest
    std::atomic<bool> isConnected_{false};
    uint64_t frequency_ = 0;
    Sideband sideband_ = Sideband::UNKNOWN;
    std::string mode_;
    bool isTransmitting_ = false;
    std::string message_;
    std::string status_ = "trx";
    std::vector<std::string> wouldLikeToJoin_;

    std::unique_ptr<SocketIoClient> client_; // last, for its thread to end first

    void onConnected_();
    void onDisconnected_();
    void onBreakList_(yyjson_val* fields);
    void sendFrequency_();
    void sendTransmit_();
    void sendMessage_();
    void sendStatus_();
};

#endif // HAMDV_REPORTER_H
