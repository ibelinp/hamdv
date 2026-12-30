//=========================================================================
// Name:            IRadeReceiver.h
// Purpose:         A receiver for RADE V2's signal, used in place of RADE's
//                  own.
//
// License:         BSD 2-clause, as the rest of FreeDV.
//=========================================================================

#ifndef VOCODERS__I_RADE_RECEIVER_H
#define VOCODERS__I_RADE_RECEIVER_H

#include "IVoiceCodec.h"
#include "pipeline/rade_text.h"

class IRadeReceiver : public IVoiceReceiver
{
public:
    // What decodes the callsign sent along with the voice (which RxStatus
    // then doesn't have), or nullptr. Not owned; set before receiving.
    virtual void setText(rade_text_t text) = 0;
};

#endif // VOCODERS__I_RADE_RECEIVER_H
