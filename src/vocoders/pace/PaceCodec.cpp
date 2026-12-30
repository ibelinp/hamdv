//=========================================================================
// Name:            PaceCodec.cpp
// Purpose:         PACE V1 (pace.c) as an IVoiceCodec.
//
// License:         BSD 2-clause, as the rest of FreeDV.
//=========================================================================

#include "../NineCallCodec.h"
#include "../VoiceCodecs.h"
#include "pace.h"

namespace {

struct Api
{
    using Handle = pace_t;
    using Status = pace_status_t;

    static constexpr auto open = pace_open;
    static constexpr auto close = pace_close;
    static constexpr auto txSetId = pace_tx_set_id;
    static constexpr auto txReset = pace_tx_reset;
    static constexpr auto tx = pace_tx;
    static constexpr auto txEnd = pace_tx_end;
    static constexpr auto rxReset = pace_rx_reset;
    static constexpr auto rx = pace_rx;
    static constexpr auto rxStatus = pace_rx_status;

    // Buffer sizes, from pace.h.
    static constexpr int TxMaxOut(int numSpeech) { return PACE_TX_MAX_OUT(numSpeech); }
    static constexpr int TX_END_MAX_OUT = PACE_TX_END_MAX_OUT;
    static constexpr int RxMaxOut(int numModem) { return PACE_RX_MAX_OUT(numModem); }

    // It's kept until the next over begins, but forgotten in time by itself:
    // on weak signals it may only be read once the over has ended.
    static constexpr bool KEEPS_CALLSIGN_BETWEEN_OVERS = false;
};

} // namespace

std::unique_ptr<IVoiceCodec> OpenPaceCodec(std::string const& weightsPath)
{
    return NineCallCodec<Api>::Open(weightsPath);
}
