//=========================================================================
// Name:            IVoiceCodec.h
// Purpose:         What a digital voice mode in src/vocoders provides.
//
// License:         BSD 2-clause, as the rest of FreeDV.
//=========================================================================

#ifndef VOCODERS__I_VOICE_CODEC_H
#define VOCODERS__I_VOICE_CODEC_H

#include "freedv_sanitizers.h"

// What receives a voice mode: 8 kHz mono modem audio (+-1) in, 16 kHz mono
// speech (+-1) out. One object is used by one thread at a time.
//
// Everything marked FREEDV_NONBLOCKING runs on the audio processing threads
// and must not allocate, lock or touch files.
class IVoiceReceiver
{
public:
    static constexpr int SPEECH_SAMPLE_RATE = 16000;
    static constexpr int MODEM_SAMPLE_RATE = 8000;

    struct RxStatus
    {
        bool sync;
        float snrDb;         // in 3 kHz
        float freqOffsetHz;
        char callsign[12];   // of the over being (or last) received, "" until it's known
    };

    virtual ~IVoiceReceiver() = default;

    // rx() can return much more speech than usual at once when it finds a
    // signal.
    virtual void resetRx() FREEDV_NONBLOCKING = 0;
    virtual int rxMaxOut(int numModem) const FREEDV_NONBLOCKING = 0;
    virtual int rx(const float* modem, int numModem, float* speechOut) FREEDV_NONBLOCKING = 0;
    virtual RxStatus rxStatus() const FREEDV_NONBLOCKING = 0;
};

// A complete voice mode, which transmits as well. FreeDV opens one for
// transmitting and another for receiving.
class IVoiceCodec : public IVoiceReceiver
{
public:
    // Transmit. setTxId() returns false if the callsign can't be sent; the
    // voice still can.
    virtual bool setTxId(const char* callsign, const char* grid) FREEDV_NONBLOCKING = 0;
    virtual void resetTx() FREEDV_NONBLOCKING = 0;
    virtual int txMaxOut(int numSpeech) const FREEDV_NONBLOCKING = 0;
    virtual int tx(const float* speech, int numSpeech, float* modemOut) FREEDV_NONBLOCKING = 0;
    virtual int txEndMaxOut() const FREEDV_NONBLOCKING = 0;
    virtual int txEnd(float* modemOut) FREEDV_NONBLOCKING = 0;
};

#endif // VOCODERS__I_VOICE_CODEC_H
