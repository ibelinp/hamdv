//==========================================================================
// Name:            HamDVReporter.cpp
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

#include "HamDVReporter.h"

#include <cstdlib>
#include <utility>

// Windows' own headers define a few of the names in LibreSSL's, which is what
// it would warn about (an error here). Nothing here uses either's.
#define LIBRESSL_DISABLE_OVERRIDE_WINCRYPT_DEFINES_WARNING
#include "SocketIoClient.h"
#include "logging/ulog.h"
#include "os/os_interface.h"

namespace {

constexpr int PROTOCOL_VERSION = 2;

// One message with its fields, which are to be added to it before it's sent.
class Message
{
public:
    Message() : doc_(yyjson_mut_doc_new(nullptr)), fields_(yyjson_mut_obj(doc_)) {}
    ~Message() { yyjson_mut_doc_free(doc_); }
    Message(Message const&) = delete;
    Message& operator=(Message const&) = delete;

    Message& add(const char* name, std::string const& value) { yyjson_mut_obj_add_strncpy(doc_, fields_, name, value.c_str(), value.size()); return *this; }
    Message& add(const char* name, const char* value) { return add(name, std::string(value)); }
    Message& add(const char* name, bool value) { yyjson_mut_obj_add_bool(doc_, fields_, name, value); return *this; }
    Message& add(const char* name, int value) { yyjson_mut_obj_add_int(doc_, fields_, name, value); return *this; }
    Message& add(const char* name, uint64_t value) { yyjson_mut_obj_add_uint(doc_, fields_, name, value); return *this; }

    void send(SocketIoClient& client, const char* event) { client.emit(event, fields_); }

    // Gives it away.
    yyjson_mut_doc* release()
    {
        yyjson_mut_doc_set_root(doc_, fields_);
        return std::exchange(doc_, nullptr);
    }

private:
    yyjson_mut_doc* doc_;
    yyjson_mut_val* fields_;
};

} // namespace

HamDVReporter::HamDVReporter(std::string hostname, std::string callsign, std::string gridSquare, std::string software, bool isReceiveOnly, bool usesTls)
    : hostname_(std::move(hostname))
    , callsign_(std::move(callsign))
    , gridSquare_(std::move(gridSquare))
    , software_(std::move(software))
    , isReceiveOnly_(isReceiveOnly)
    , usesTls_(usesTls)
    , client_(std::make_unique<SocketIoClient>())
{
}

HamDVReporter::~HamDVReporter() = default;

void HamDVReporter::connect()
{
    client_->setAuthDictionary(Message()
        .add("role", "report_wo")
        .add("callsign", callsign_)
        .add("grid_square", gridSquare_)
        .add("version", software_)
        .add("rx_only", isReceiveOnly_)
        .add("os", GetOperatingSystemString())
        .add("protocol_version", PROTOCOL_VERSION)
        .release()); // (which frees it)
    client_->setOnConnectErrorFn([this](std::string const& reason) {
        log_warn("The HamDV map refused %s (%s)", callsign_.c_str(), reason.empty() ? "no reason given" : reason.c_str());
    });
    client_->setOnDisconnectFn([this]() { onDisconnected_(); });
    client_->on("connection_successful", [this](yyjson_val*) { onConnected_(); });
    client_->on("break_list", [this](yyjson_val* fields) { onBreakList_(fields); });

#if defined(ENABLE_TLS_SUPPORT)
    bool usesTls = usesTls_;
#else
    bool usesTls = false;
#endif // defined(ENABLE_TLS_SUPPORT)
    int port = usesTls ? 443 : 80;
    std::string host = hostname_;
    if (auto colon = host.find(':'); colon != std::string::npos)
    {
        port = std::atoi(host.c_str() + colon + 1);
        host.resize(colon);
    }
    client_->connect(host.c_str(), port, true, usesTls);
}

void HamDVReporter::onConnected_()
{
    std::lock_guard<std::mutex> lock(mutex_);
    isConnected_.store(true, std::memory_order_release);
    sendFrequency_();
    sendTransmit_();
    sendMessage_();
    sendStatus_(); // (also the usual one: it's only told who'd like to join after that)
}

void HamDVReporter::onDisconnected_()
{
    std::lock_guard<std::mutex> lock(mutex_);
    isConnected_.store(false, std::memory_order_release);
    wouldLikeToJoin_.clear();
}

// Always all of them.
void HamDVReporter::onBreakList_(yyjson_val* fields)
{
    constexpr std::size_t MOST_CALLSIGNS = 50;
    constexpr std::size_t LONGEST_CALLSIGN = 20;

    std::vector<std::string> callsigns;
    yyjson_val* list = yyjson_obj_get(fields, "callsigns");
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_val* item = nullptr;
    yyjson_arr_foreach(list, index, count, item)
    {
        if (!yyjson_is_str(item) || callsigns.size() >= MOST_CALLSIGNS) continue;
        std::string callsign;
        for (const char* c = yyjson_get_str(item); *c != '\0' && callsign.size() < LONGEST_CALLSIGN; c++)
        {
            bool isAllowed = (*c >= 'A' && *c <= 'Z') || (*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '/' || *c == '-';
            if (isAllowed) callsign += *c;
        }
        if (!callsign.empty()) callsigns.push_back(std::move(callsign));
    }

    std::lock_guard<std::mutex> lock(mutex_);
    wouldLikeToJoin_ = std::move(callsigns);
}

std::vector<std::string> HamDVReporter::wouldLikeToJoin()
{
    std::lock_guard<std::mutex> lock(mutex_);
    return wouldLikeToJoin_;
}

void HamDVReporter::freqChange(uint64_t frequency)
{
    std::lock_guard<std::mutex> lock(mutex_);
    frequency_ = frequency;
    sendFrequency_();
}

void HamDVReporter::sidebandChange(Sideband sideband)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (sideband == sideband_) return;
    sideband_ = sideband;
    sendFrequency_();
}

void HamDVReporter::transmit(std::string mode, bool tx)
{
    std::lock_guard<std::mutex> lock(mutex_);
    mode_ = std::move(mode);
    isTransmitting_ = tx;
    sendTransmit_();
}

void HamDVReporter::updateMessage(std::string const& message)
{
    std::lock_guard<std::mutex> lock(mutex_);
    message_ = message;
    sendMessage_();
}

void HamDVReporter::setStatus(std::string const& status)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (status == status_) return;
    status_ = status;
    sendStatus_();
}

void HamDVReporter::addReceiveRecord(std::string callsign, std::string mode, uint64_t, signed char snr)
{
    if (!isConnected()) return;
    Message().add("callsign", callsign).add("mode", mode).add("snr", (int)snr).send(*client_, "rx_report");
}

void HamDVReporter::sendFrequency_()
{
    if (!isConnected()) return;
    Message().add("freq", frequency_).add("sideband", SidebandName(sideband_)).send(*client_, "freq_change");
}

void HamDVReporter::sendTransmit_()
{
    if (!isConnected()) return;
    Message().add("mode", mode_).add("transmitting", isTransmitting_).send(*client_, "tx_report");
}

void HamDVReporter::sendMessage_()
{
    if (!isConnected()) return;
    Message().add("message", message_).send(*client_, "message_update");
}

void HamDVReporter::sendStatus_()
{
    if (!isConnected()) return;
    Message().add("status", status_).send(*client_, "status_report");
}
