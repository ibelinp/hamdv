//=========================================================================
// Name:            NoraV2Codec.cpp
// Purpose:         NORA V2 (nora2.c) as an IVoiceCodec.
//
// License:         BSD 2-clause, as the rest of FreeDV.
//=========================================================================

#include "../NineCallCodec.h"
#include "../VoiceCodecs.h"
#include "nora2.h"

namespace {

struct Api
{
    using Handle = nora2_t;
    using Status = nora2_status_t;

    static constexpr auto open = nora2_open;
    static constexpr auto close = nora2_close;
    static constexpr auto txSetId = nora2_tx_set_id;
    static constexpr auto txReset = nora2_tx_reset;
    static constexpr auto tx = nora2_tx;
    static constexpr auto txEnd = nora2_tx_end;
    static constexpr auto rxReset = nora2_rx_reset;
    static constexpr auto rx = nora2_rx;
    static constexpr auto rxStatus = nora2_rx_status;

    // Buffer sizes, from nora2.h.
    static constexpr int TxMaxOut(int numSpeech) { return numSpeech / 2 + 1024; }
    static constexpr int TX_END_MAX_OUT = 6144;
    static constexpr int RxMaxOut(int numModem) { return NORA2_RX_MAX_OUT(numModem); }

    static constexpr bool KEEPS_CALLSIGN_BETWEEN_OVERS = false;
};

} // namespace

std::unique_ptr<IVoiceCodec> OpenNoraV2Codec(std::string const& weightsPath)
{
    return NineCallCodec<Api>::Open(weightsPath);
}
