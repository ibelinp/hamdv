//=========================================================================
// Name:            MondrianCodec.cpp
// Purpose:         Mondrian (mondrian.c) as an IVoiceCodec.
//
// License:         BSD 2-clause, as the rest of FreeDV.
//=========================================================================

#include "../NineCallCodec.h"
#include "../VoiceCodecs.h"
#include "mondrian.h"

namespace {

struct Api
{
    using Handle = mondrian_t;
    using Status = mondrian_status_t;

    static constexpr auto open = mondrian_open;
    static constexpr auto close = mondrian_close;
    static constexpr auto txSetId = mondrian_tx_set_id;
    static constexpr auto txReset = mondrian_tx_reset;
    static constexpr auto tx = mondrian_tx;
    static constexpr auto txEnd = mondrian_tx_end;
    static constexpr auto rxReset = mondrian_rx_reset;
    static constexpr auto rx = mondrian_rx;
    static constexpr auto rxStatus = mondrian_rx_status;

    // Buffer sizes, from mondrian.h.
    static constexpr int TxMaxOut(int numSpeech) { return numSpeech / 2 + 1024; }
    static constexpr int TX_END_MAX_OUT = 2048;
    static constexpr int RxMaxOut(int numModem) { return MONDRIAN_RX_MAX_OUT(numModem); }

    static constexpr bool KEEPS_CALLSIGN_BETWEEN_OVERS = true;
};

} // namespace

std::unique_ptr<IVoiceCodec> OpenMondrianCodec(std::string const& weightsPath)
{
    return NineCallCodec<Api>::Open(weightsPath);
}
