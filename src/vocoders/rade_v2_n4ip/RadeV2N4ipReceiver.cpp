//=========================================================================
// Name:            RadeV2N4ipReceiver.cpp
// Purpose:         N4IP's neural receiver for RADE V2 (rx2.c) as an
//                  IRadeReceiver.
//
// License:         BSD 2-clause, as the rest of FreeDV.
//=========================================================================

#include <algorithm>

#include "../IRadeReceiver.h"
#include "../VoiceCodecs.h"

extern "C"
{
#include "names.h"
#include "rx2.h"
}

namespace {

// The fewest modem samples rx2_process() takes, and what it gives for a frame.
constexpr int MIN_MODEM_SAMPLES = 120;
constexpr int SPEECH_FRAME_SAMPLES = 640;

class RadeV2N4ipReceiver final : public IRadeReceiver
{
public:
    explicit RadeV2N4ipReceiver(rx2* handle) : handle_(handle) { }
    ~RadeV2N4ipReceiver() override { rx2_close(handle_); }

    RadeV2N4ipReceiver(RadeV2N4ipReceiver const&) = delete;
    RadeV2N4ipReceiver& operator=(RadeV2N4ipReceiver const&) = delete;

    void setText(rade_text_t text) override { text_ = text; }

    // The library only allocates memory and reads files in rx2_open()
    // (checked for the version in this repository; check again when updating
    // it).
    FREEDV_BEGIN_VERIFIED_SAFE

    // As RADE's own receiver, it's left to find out by itself that the signal
    // it had is gone.
    void resetRx() FREEDV_NONBLOCKING override
    {
        numPending_ = 0;
        resetText_();
    }

    int rxMaxOut(int numModem) const FREEDV_NONBLOCKING override
    {
        int maxCalls = (numModem + RX2_IN_MAX) / MIN_MODEM_SAMPLES + 1;
        return maxCalls * SPEECH_FRAME_SAMPLES + RX2_OUT_MAX;
    }

    int rx(const float* modem, int numModem, float* speechOut) FREEDV_NONBLOCKING override
    {
        int numOut = 0;
        while (true)
        {
            // It takes a little more or less at a time to follow the other
            // station's clock.
            int needed = rx2_nin(handle_);
            int count = std::min(needed - numPending_, numModem);
            std::copy(modem, modem + count, pending_ + numPending_);
            numPending_ += count;
            modem += count;
            numModem -= count;
            if (numPending_ < needed) return numOut;
            numPending_ = 0;

            bool wasInSync = rx2_sync(handle_) != 0;
            int numSpeech = rx2_process(handle_, pending_, speechOut + numOut);
            numOut += numSpeech;

            if (numSpeech > 0 && text_ != nullptr)
            {
                rade_text_rx_symbol(text_, rx2_text(handle_));
            }

            // The place in the sender's text is lost with the signal.
            if (wasInSync && rx2_sync(handle_) == 0) resetText_();
        }
    }

    RxStatus rxStatus() const FREEDV_NONBLOCKING override
    {
        RxStatus result{};
        result.sync = rx2_sync(handle_) != 0;
        result.snrDb = rx2_snr(handle_);
        result.freqOffsetHz = rx2_tuning(handle_);
        return result;
    }

private:
    void resetText_() FREEDV_NONBLOCKING
    {
        if (text_ != nullptr) rade_text_rx_reset(text_);
    }

    FREEDV_END_VERIFIED_SAFE

    rx2* handle_;
    rade_text_t text_ = nullptr;
    float pending_[RX2_IN_MAX] = {};
    int numPending_ = 0;
};

} // namespace

std::unique_ptr<IRadeReceiver> OpenRadeV2N4ipReceiver(std::string const& weightsPath)
{
    auto handle = rx2_open(weightsPath.c_str());
    if (handle == nullptr) return nullptr;
    return std::make_unique<RadeV2N4ipReceiver>(handle);
}
