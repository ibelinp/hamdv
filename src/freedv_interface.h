//==========================================================================
// Name:            freedv_interface.h
// Purpose:         Implements a wrapper around the Codec2 FreeDV interface.
// Created:         March 31, 2021
// Authors:         Mooneer Salem
// 
// License:
//
//  This program is free software; you can redistribute it and/or modify
//  it under the terms of the GNU Lesser General Public License version 2.1,
//  as published by the Free Software Foundation.  This program is
//  distributed in the hope that it will be useful, but WITHOUT ANY
//  WARRANTY; without even the implied warranty of MERCHANTABILITY or
//  FITNESS FOR A PARTICULAR PURPOSE.  See the GNU Lesser General Public
//  License for more details.
//
//  You should have received a copy of the GNU Lesser General Public License
//  along with this program; if not, see <http://www.gnu.org/licenses/>.
//
//==========================================================================

#ifndef FREEDV_INTERFACE_H
#define FREEDV_INTERFACE_H

#include <pthread.h>

#include <deque>
#include <algorithm>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <queue>
#include <future>
#include <atomic>

#include "mistune_state.h"

#include "pipeline/modem_stats.h"

// RADE required include files
#include "rade_api.h"
#include "rade_speech.h"
#include "pipeline/rade_text.h"

#include "util/IRealtimeHelper.h"
#include "freedv_sanitizers.h"
#include "util/realtime_fp.h"
#include "util/GenericFIFO.h"

#include "vocoders/IRadeReceiver.h"
#include "vocoders/IVoiceCodec.h"
#include "vocoders/VoiceCodecTransmitStep.h"
#include "vocoders/VoiceMode.h"

class IPipelineStep;
class RADETransmitStep;
class RADEReceiveStep;

class FreeDVInterface
{
public:
    FreeDVInterface();
    virtual ~FreeDVInterface();
    
    // The mode the next start() uses. Not to be changed while running.
    void setMode(VoiceMode const& mode) { mode_.store(&mode); }
    VoiceMode const& getMode() const { return *mode_.load(); }

    // Not running afterwards if the mode's weights couldn't be used.
    // Callsigns are always received; sendsCallsign: whether RADE's own text
    // (see setReliableText()) is sent too.
    void start(int fifoSizeMs, bool sendsCallsign, bool verbose = false);
    void stop();
    bool isRunning() const { return rade_.load() != nullptr || codecsRunning_.load(); }
    
    // As sent in reports.
    const char* getCurrentModeStr() const;
    const char* getCurrentTxModeStr() const;
    
    int getTotalBits();
    int getTotalBitErrors();
    
    float getVariance() const;
    
    int getErrorPattern(short** outputPattern);
    
    int getSync() const;
    MistuneState getMistuneState() const;

    void setSync(int val) FREEDV_NONBLOCKING;
    
    void setTextCallbackFn(void (*rxFunc)(void *, char), char (*txFunc)(void *));
    
    int getTxModemSampleRate() const FREEDV_NONBLOCKING;
    int getTxSpeechSampleRate() const;
    int getTxNumSpeechSamples() const;
    int getTxNNomModemSamples() const FREEDV_NONBLOCKING;
    
    int getRxModemSampleRate() const;
    int getRxNumModemSamples() const;
    int getRxNumSpeechSamples() const FREEDV_NONBLOCKING;
    int getRxSpeechSampleRate() const FREEDV_NONBLOCKING;
    
    void setCarrierAmplitude(int c, float amp);

    float getCurrentRxModemOffset();
    
    struct MODEM_STATS* getCurrentRxModemStats() { return &modemStatsList_[0]; }
    
    void resetReliableText();
    const char* getReliableText();
    // The grid square is only sent by modes that have room for it.
    void setReliableText(const char* callsign, const char* gridSquare = "");
    
    IPipelineStep* createTransmitPipeline(
        int inputSampleRate, 
        int outputSampleRate); 
    IPipelineStep* createReceivePipeline(
        int inputSampleRate, int outputSampleRate,
        realtime_fp<std::atomic<int>*()> const& getRxStateFn,
        realtime_fp<float()> const& getFreqOffsetFn,
        realtime_fp<float*()> const& getSigPwrAvgFn
    );

    void restartTxVocoder() FREEDV_NONBLOCKING;

    // Whether more of the end of the over is still to be fetched from the
    // transmit pipeline: some modes' ends are too long for one go. Only for
    // the TX thread, as restartTxVocoder().
    bool isMoreTxWaiting() const FREEDV_NONBLOCKING;
 
    float getSNREstimate();
    
private:
    struct ReceivePipelineState
    {
        realtime_fp<std::atomic<int>*()> getRxStateFn;
        realtime_fp<float()> getFreqOffsetFn;
        realtime_fp<float*()> getSigPwrAvgFn;
    };

    static void OnRadeTextRx_(rade_text_t rt, const char* txt_ptr, int length, void* state);
    
    static void OnCodecStatus_(void* state, IVoiceCodec::RxStatus const& status, const char* newCallsign) FREEDV_NONBLOCKING;
    void startCodecs_();

    static float GetMinimumSNR_(int mode);
    
    void (*textRxFunc_)(void *, char);
    
    struct MODEM_STATS* modemStatsList_;
    
    std::string receivedReliableText_;
    std::mutex reliableTextMutex_;

    // Held while the modem handles (rade_ / radeTextPtr_ / lpcnetEncState_)
    // are created or released, so a callsign handed over on one thread can't
    // be used with handles another thread is freeing. The real-time getters
    // aren't covered (they mustn't block); they rely on stop() releasing
    // rade_ before closing it.
    std::mutex modemLifetimeMutex_;
  
    // Atomic because isRunning() is read from the UI (e.g. the reporter
    // dialog's queued actions) while start()/stop() run on the
    // Start/Stop worker threads.
    std::atomic<struct rade*> rade_;
    rade_speech_dec* speechDec_;
    rade_speech_enc* speechEnc_;
    RADETransmitStep *radeTxStep_;
    std::atomic<int> sync_;
    std::atomic<int> mistuneState_;
    std::atomic<int> radeSnr_;
    std::atomic<float> rxFreqOffset_; // published by the RX thread for the GUI
    rade_text_t radeTextPtr_;
    std::unique_ptr<IRadeReceiver> radeReceiver_; // nullptr: RADE's own receiver is used
    
    static constexpr int RELIABLE_TEXT_FIFO_SIZE = 64;
    GenericFIFO<char> reliableTextFifo_;

    void radeSyncFn_(RADEReceiveStep* step) FREEDV_NONBLOCKING;

    std::atomic<VoiceMode const*> mode_;

    // For modes other than RADE (see src/vocoders), which use none of the
    // RADE handles above: a codec each for transmitting and receiving, as
    // they're used on different threads.
    std::atomic<bool> codecsRunning_;
    std::unique_ptr<IVoiceCodec> txCodec_;
    std::unique_ptr<IVoiceCodec> rxCodec_;
    VoiceCodecTransmitStep* codecTxStep_; // owned by the TX pipeline, as radeTxStep_
    realtime_fp<std::atomic<int>*()> codecRxStateFn_;
    bool sendsReliableText_ = false;

    static constexpr int STATION_ID_FIFO_SIZE = 64;
    GenericFIFO<VoiceCodecTransmitStep::StationId> stationIdFifo_;

    // What the audio pipeline and its FIFOs are sized by, with a mode other
    // than RADE running; 0 with none.
    int codecFrameSize_(int VoiceMode::* size) const { return codecsRunning_.load() ? getMode().*size : 0; }
};

#endif // FREEDV_INTERFACE_H
