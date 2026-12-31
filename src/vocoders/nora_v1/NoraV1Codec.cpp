//=========================================================================
// Name:            NoraV1Codec.cpp
// Purpose:         NORA V1 (nora.c) as an IVoiceCodec.
//
// License:         BSD 2-clause, as the rest of FreeDV.
//=========================================================================

#include "../NineCallCodec.h"
#include "../VoiceCodecs.h"
#include "nora.h"

namespace {

struct Api
{
    using Handle = nora_t;
    using Status = nora_status_t;

    static constexpr auto open = nora_open;
    static constexpr auto close = nora_close;
    static constexpr auto txSetId = nora_tx_set_id;
    static constexpr auto txReset = nora_tx_reset;
    static constexpr auto tx = nora_tx;
    static constexpr auto txEnd = nora_tx_end;
    static constexpr auto rxReset = nora_rx_reset;
    static constexpr auto rx = nora_rx;
    static constexpr auto rxStatus = nora_rx_status;

    // Buffer sizes, from nora.h.
    static constexpr int TxMaxOut(int numSpeech) { return numSpeech / 2 + 1024; }
    static constexpr int TX_END_MAX_OUT = 2048;
    static constexpr int RxMaxOut(int numModem) { return NORA_RX_MAX_OUT(numModem); }

    static constexpr bool KEEPS_CALLSIGN_BETWEEN_OVERS = true;
};

} // namespace

std::unique_ptr<IVoiceCodec> OpenNoraV1Codec(std::string const& weightsPath)
{
    return NineCallCodec<Api>::Open(weightsPath);
}
