//=========================================================================
// Name:            VoiceCodecTransmitStep.h
// Purpose:         Transmit pipeline step for the modes in src/vocoders
//                  (as RADETransmitStep is for RADE).
//
// License:         BSD 2-clause, as the rest of FreeDV.
//=========================================================================

#ifndef VOCODERS__VOICE_CODEC_TRANSMIT_STEP_H
#define VOCODERS__VOICE_CODEC_TRANSMIT_STEP_H

#include <memory>

#include "IPipelineStep.h"
#include "IVoiceCodec.h"
#include "util/GenericFIFO.h"

class VoiceCodecTransmitStep : public IPipelineStep
{
public:
    // Your station, for the mode to send. Written by any one thread to the
    // FIFO given below, and taken from it by the TX thread, as the codec
    // can't be used from two.
    struct StationId
    {
        char callsign[16];
        char grid[8];
    };

    // Neither is owned; both must outlive this.
    VoiceCodecTransmitStep(IVoiceCodec& codec, GenericFIFO<StationId>& ids);
    virtual ~VoiceCodecTransmitStep() = default;

    int getInputSampleRate() const FREEDV_NONBLOCKING override;
    int getOutputSampleRate() const FREEDV_NONBLOCKING override;

    // No input: what restartVocoder() queued, up to MAX_OUTPUT_SAMPLES of it at
    // a time (see numWaiting()).
    short* execute(short* inputSamples, int numInputSamples, int* numOutputSamples) FREEDV_NONBLOCKING override;
    void reset() FREEDV_NONBLOCKING override;

    // Ends the over: queues everything the mode still sends, and a moment of
    // silence.
    void restartVocoder() FREEDV_NONBLOCKING;

    // How much is still to be fetched. (Call it from the TX thread.)
    int numWaiting() const FREEDV_NONBLOCKING { return outputFifo_.numUsed(); }

    // Silence sent after the end of an over, so that all of it makes it onto
    // the air on every radio (as in RADETransmitStep).
    static constexpr int SILENCE_SAMPLES = 200 * IVoiceCodec::MODEM_SAMPLE_RATE / 1000;

    // What TxRxThread has room for at a time is a second, less a little for
    // what a resampler may add.
    static constexpr int MAX_OUTPUT_SAMPLES = 970 * IVoiceCodec::MODEM_SAMPLE_RATE / 1000;

private:
    IVoiceCodec& codec_;
    GenericFIFO<StationId>& ids_;

    std::unique_ptr<float[]> speech_;
    std::unique_ptr<float[]> modem_;
    std::unique_ptr<short[]> modemShort_;
    std::unique_ptr<short[]> outputSamples_;
    GenericFIFO<short> outputFifo_;

    void takeStationId_() FREEDV_NONBLOCKING;
    void queue_(int numModem) FREEDV_NONBLOCKING;
};

#endif // VOCODERS__VOICE_CODEC_TRANSMIT_STEP_H
