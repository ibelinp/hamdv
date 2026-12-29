//=========================================================================
// Name:            VoiceCodecTransmitStep.cpp
// Purpose:         Transmit pipeline step for the modes in src/vocoders.
//
// License:         BSD 2-clause, as the rest of FreeDV.
//=========================================================================

#include <algorithm>
#include <cassert>
#include <cstring>

#include "VoiceCodecTransmitStep.h"
#include "util/logging/ulog.h"

namespace {

// Speech given to the codec at a time (120 ms).
constexpr int SPEECH_BLOCK = 1920;

} // namespace

VoiceCodecTransmitStep::VoiceCodecTransmitStep(IVoiceCodec& codec, GenericFIFO<StationId>& ids)
    : codec_(codec)
    , ids_(ids)
    , speech_(std::make_unique<float[]>(SPEECH_BLOCK))
    , modem_(std::make_unique<float[]>(std::max(codec.txMaxOut(SPEECH_BLOCK), codec.txEndMaxOut() + SILENCE_SAMPLES)))
    , modemShort_(std::make_unique<short[]>(std::max(codec.txMaxOut(SPEECH_BLOCK), codec.txEndMaxOut() + SILENCE_SAMPLES)))
    , outputSamples_(std::make_unique<short[]>(IVoiceCodec::MODEM_SAMPLE_RATE))
    // Everything at the end of an over, besides up to a second not fetched yet.
    , outputFifo_(codec.txEndMaxOut() + SILENCE_SAMPLES + 2 * IVoiceCodec::MODEM_SAMPLE_RATE)
{
    codec_.resetTx();
}

int VoiceCodecTransmitStep::getInputSampleRate() const FREEDV_NONBLOCKING
{
    return IVoiceCodec::SPEECH_SAMPLE_RATE;
}

int VoiceCodecTransmitStep::getOutputSampleRate() const FREEDV_NONBLOCKING
{
    return IVoiceCodec::MODEM_SAMPLE_RATE;
}

short* VoiceCodecTransmitStep::execute(short* inputSamples, int numInputSamples, int* numOutputSamples) FREEDV_NONBLOCKING
{
    takeStationId_();

    while (numInputSamples > 0)
    {
        int block = std::min(numInputSamples, SPEECH_BLOCK);
        ConvertToFloatSampleType_<float, short>(inputSamples, speech_.get(), block);
        inputSamples += block;
        numInputSamples -= block;
        queue_(codec_.tx(speech_.get(), block, modem_.get()));
    }

    *numOutputSamples = std::min(outputFifo_.numUsed(), (int)IVoiceCodec::MODEM_SAMPLE_RATE);
    if (*numOutputSamples > 0)
    {
        outputFifo_.read(outputSamples_.get(), *numOutputSamples);
    }
    return outputSamples_.get();
}

void VoiceCodecTransmitStep::restartVocoder() FREEDV_NONBLOCKING
{
    int numModem = codec_.txEnd(modem_.get());
    assert(numModem <= codec_.txEndMaxOut());
    memset(&modem_[numModem], 0, SILENCE_SAMPLES * sizeof(float));
    queue_(numModem + SILENCE_SAMPLES);

    // Ready for the next over.
    codec_.resetTx();
}

void VoiceCodecTransmitStep::reset() FREEDV_NONBLOCKING
{
    outputFifo_.reset();
    codec_.resetTx();
}

void VoiceCodecTransmitStep::takeStationId_() FREEDV_NONBLOCKING
{
    StationId id;
    while (ids_.read(&id, 1) == 0)
    {
        bool canSend = codec_.setTxId(id.callsign, id.grid);
        if (!canSend)
        {
            FREEDV_BEGIN_VERIFIED_SAFE
            log_warn("This mode can't send the callsign %s; transmitting without it", id.callsign);
            FREEDV_END_VERIFIED_SAFE
        }
    }
}

void VoiceCodecTransmitStep::queue_(int numModem) FREEDV_NONBLOCKING
{
    if (numModem <= 0) return;

    ConvertToIntSampleType_<short, float>(modem_.get(), modemShort_.get(), numModem);
    if (outputFifo_.write(modemShort_.get(), numModem) != 0)
    {
        FREEDV_BEGIN_VERIFIED_SAFE
        log_warn("Could not queue %d modem samples (free = %d)", numModem, outputFifo_.numFree());
        FREEDV_END_VERIFIED_SAFE
    }
}
