//=========================================================================
// Name:            NineCallCodec.h
// Purpose:         Adapts the C libraries of NORA, PACE and Mondrian, which
//                  all have the same nine calls, to IVoiceCodec.
//
// License:         BSD 2-clause, as the rest of FreeDV.
//=========================================================================

#ifndef VOCODERS__NINE_CALL_CODEC_H
#define VOCODERS__NINE_CALL_CODEC_H

#include <cstring>
#include <memory>
#include <string>

#include "IVoiceCodec.h"

// Api names the library's types, calls and buffer sizes; see
// nora_v2/NoraV2Codec.cpp for an example.
template<typename Api>
class NineCallCodec final : public IVoiceCodec
{
public:
    // nullptr if the weights can't be used.
    static std::unique_ptr<IVoiceCodec> Open(std::string const& weightsPath)
    {
        auto handle = Api::open(weightsPath.c_str());
        if (handle == nullptr) return nullptr;
        return std::unique_ptr<IVoiceCodec>(new NineCallCodec(handle));
    }

    ~NineCallCodec() override { Api::close(handle_); }

    NineCallCodec(NineCallCodec const&) = delete;
    NineCallCodec& operator=(NineCallCodec const&) = delete;

    // The libraries only allocate memory and read files in their open call
    // (checked for the versions in this repository; check again when
    // updating one).
    FREEDV_BEGIN_VERIFIED_SAFE

    bool setTxId(const char* callsign, const char* grid) FREEDV_NONBLOCKING override
    {
        return Api::txSetId(handle_, callsign, grid) == 0;
    }

    void resetTx() FREEDV_NONBLOCKING override { Api::txReset(handle_); }
    int txMaxOut(int numSpeech) const FREEDV_NONBLOCKING override { return Api::TxMaxOut(numSpeech); }
    int tx(const float* speech, int numSpeech, float* modemOut) FREEDV_NONBLOCKING override
    {
        return Api::tx(handle_, speech, numSpeech, modemOut);
    }

    int txEndMaxOut() const FREEDV_NONBLOCKING override { return Api::TX_END_MAX_OUT; }
    int txEnd(float* modemOut) FREEDV_NONBLOCKING override { return Api::txEnd(handle_, modemOut); }

    void resetRx() FREEDV_NONBLOCKING override
    {
        Api::rxReset(handle_);
        unsyncedSamples_ = 0;
    }

    int rxMaxOut(int numModem) const FREEDV_NONBLOCKING override { return Api::RxMaxOut(numModem); }
    int rx(const float* modem, int numModem, float* speechOut) FREEDV_NONBLOCKING override
    {
        int numOut = Api::rx(handle_, modem, numModem, speechOut);

        if constexpr (Api::KEEPS_CALLSIGN_BETWEEN_OVERS)
        {
            // Left alone, it would name the previous station at the start of
            // the next one's over.
            auto status = rxStatus();
            unsyncedSamples_ = status.sync ? 0 : unsyncedSamples_ + numModem;
            if (unsyncedSamples_ >= MODEM_SAMPLE_RATE && status.callsign[0] != 0)
            {
                resetRx();
            }
        }

        return numOut;
    }

    RxStatus rxStatus() const FREEDV_NONBLOCKING override
    {
        typename Api::Status status{};
        Api::rxStatus(handle_, &status);

        RxStatus result{};
        result.sync = status.sync != 0;
        result.snrDb = status.snr_db;
        result.freqOffsetHz = status.freq_offset;
        static_assert(sizeof(status.callsign) == sizeof(result.callsign));
        memcpy(result.callsign, status.callsign, sizeof(result.callsign));
        result.callsign[sizeof(result.callsign) - 1] = 0;
        return result;
    }

    FREEDV_END_VERIFIED_SAFE

private:
    explicit NineCallCodec(typename Api::Handle* handle) : handle_(handle)
    {
        Api::txReset(handle_);
        Api::rxReset(handle_);
    }

    typename Api::Handle* handle_;
    int unsyncedSamples_ = 0;
};

#endif // VOCODERS__NINE_CALL_CODEC_H
