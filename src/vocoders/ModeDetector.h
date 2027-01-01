//=========================================================================
// Name:            ModeDetector.h
// Purpose:         Which digital voice mode is on the air, whatever mode
//                  FreeDV is set to.
//
// License:         BSD 2-clause, as the rest of FreeDV.
//=========================================================================

#ifndef VOCODERS__MODE_DETECTOR_H
#define VOCODERS__MODE_DETECTOR_H

#include <memory>

struct dvd;

// Wraps dv_detect. Use from one thread. It only tells what it hears: it never
// changes the mode or anything else.
class ModeDetector
{
public:
    static constexpr int MODEM_SAMPLE_RATE = 8000;

    // How long a mode is remembered after its signal ended.
    static constexpr int REMEMBER_SECONDS = 30;

    struct Heard
    {
        const char* modeId;  // as in VoiceMode, or "RADEV1", which FreeDV doesn't have. nullptr: nothing
        const char* name;
        bool isNow;          // else it's a while ago:
        int secondsAgo;
        bool hasMeasurements; // whether the rest is known. It's the latest that was good:
        float score;         // how sure: 8 is just enough, 20 is beyond doubt
        float offsetHz;      // how far above its place the signal is
        // How fast the path fades, in Hz (Doppler spread): over the last few
        // seconds, and the fastest in the last 15. 0: not known, which it
        // never is for RADE V2.
        float fadingHz;
        float fastestFadingHz;
    };

    ModeDetector();
    ~ModeDetector();

    // Off, it does nothing and needs no memory.
    void setEnabled(bool enabled);
    bool isEnabled() const { return detector_ != nullptr; }

    // The radio's audio, at MODEM_SAMPLE_RATE.
    void push(const short* samples, int numSamples);

    // Forgets everything: when it's no longer the same signal (after tuning
    // or transmitting).
    void reset();

    Heard heard() const;

private:
    struct Close { void operator()(dvd* detector) const; };

    std::unique_ptr<dvd, Close> detector_;
    int mode_;            // the last one heard, or DVD_NONE
    bool isNow_;
    long long numSamples_;
    long long endedAt_;   // in samples, as is the next
    long long measuredAt_;
    float score_;
    float offsetHz_;
    long long fadingAt_;  // in samples
    float fadingHz_;
    float fastestFadingHz_;
};

#endif // VOCODERS__MODE_DETECTOR_H
