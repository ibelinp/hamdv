//=========================================================================
// Name:            VoiceCodecReceiveStep.h
// Purpose:         Receive pipeline step for the modes in src/vocoders
//                  (as RADEReceiveStep is for RADE).
//
// License:         BSD 2-clause, as the rest of FreeDV.
//=========================================================================

#ifndef VOCODERS__VOICE_CODEC_RECEIVE_STEP_H
#define VOCODERS__VOICE_CODEC_RECEIVE_STEP_H

#include <memory>

#include "IPipelineStep.h"
#include "IVoiceCodec.h"
#include "util/GenericFIFO.h"
#include "util/realtime_fp.h"

class VoiceCodecReceiveStep : public IPipelineStep
{
public:
    // The receiver isn't owned and must outlive this. statusFn is called on the
    // RX thread with the given state whenever audio's been received;
    // newCallsign is nullptr unless a callsign was just decoded.
    using StatusFn = realtime_fp<void(void*, IVoiceReceiver::RxStatus const&, const char*)>;

    VoiceCodecReceiveStep(IVoiceReceiver& receiver, realtime_fp<float()> const& freqOffsetFn, StatusFn const& statusFn, void* state);
    virtual ~VoiceCodecReceiveStep() = default;

    int getInputSampleRate() const FREEDV_NONBLOCKING override;
    int getOutputSampleRate() const FREEDV_NONBLOCKING override;
    short* execute(short* inputSamples, int numInputSamples, int* numOutputSamples) FREEDV_NONBLOCKING override;
    void reset() FREEDV_NONBLOCKING override;

private:
    IVoiceReceiver& receiver_;
    realtime_fp<float()> freqOffsetFn_;
    StatusFn statusFn_;
    void* state_;

    // Click tuning: moves the received audio by freqOffsetFn_() Hz, using
    // its Hilbert transform.
    static constexpr int HILBERT_HALF_LENGTH = 63;
    static constexpr int HILBERT_LENGTH = 2 * HILBERT_HALF_LENGTH + 1;
    float hilbertTaps_[HILBERT_LENGTH];
    float history_[2 * HILBERT_LENGTH]; // written twice, so the latest are always contiguous
    int historyIdx_;
    double phase_;

    std::unique_ptr<float[]> modem_;
    std::unique_ptr<float[]> speech_;
    std::unique_ptr<short[]> speechShort_;
    std::unique_ptr<short[]> outputSamples_;
    GenericFIFO<short> outputFifo_;
    char lastCallsign_[sizeof(IVoiceReceiver::RxStatus::callsign)];

    void shiftFrequency_(float* samples, int numSamples, float offsetHz) FREEDV_NONBLOCKING;
    void queueSpeech_(int numSpeech) FREEDV_NONBLOCKING;
};

#endif // VOCODERS__VOICE_CODEC_RECEIVE_STEP_H
