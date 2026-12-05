/*****************************************************************************
* | File      	:   DoubleTapDetector.h
* | Author      :   poconoco, https://www.youtube.com/@nocomake
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Double-tap gesture detector from a single accelerometer axis.
******************************************************************************/
#ifndef DOUBLETAP_H
#define DOUBLETAP_H

#include <cmath>
#include <cstdint>

// Detects the classic phone-style "double tap" gesture from one raw
// accelerometer axis (in mg). A tap is a fast, brief spike: the reading
// jumps by a lot within a couple of milliseconds. Shaking or tilting the
// pendant can move the reading just as far, but smoothly, over tens of
// milliseconds -- so what's measured here is how much the reading changed
// over the last ~2-3 ms. Two such jumps close together are a double-tap.
//
// Feed it *every* sample of the IMU's 1 kHz stream (QMI8658_stream_*), not
// one sample per frame: a tap spike is only a millisecond or two long, and
// reading once per 2.5-3 ms frame used to miss it a lot of the time -- most
// of all on CPU-heavy Faces, whose frames are longer. (The thresholds below
// were tuned when this compared consecutive frames, i.e. a change over about
// 2.5 ms; comparing against the samples 2 and 3 ms back keeps that meaning.)
//
// Optionally only knocks from one side count (setRequiredSign): a tap on the
// screen shoves the board towards its back, so the first spike of the knock
// has the sign of that shove, while the pendant bouncing against the wearer
// hits it from the back and spikes the other way. Only the *first* spike of
// a knock decides: the board then rings both ways, and that ringing is
// ignored whichever way the knock went. The direction is taken from the
// first big departure from the calm reading just before the knock -- not
// from the 2-3 ms change that trips the threshold, which for a moderate
// knock is often the swing back *down* from the first spike.
class DoubleTapDetector {
public:
    // +1 / -1: only knocks whose first spike is positive / negative count;
    // 0: any knock counts.
    void setRequiredSign(int sign) { requiredSign_ = sign; }

    // The last knock seen (above the threshold), for tuning: its first
    // spike in mg and whether it counted. Returns false if none since the
    // last call.
    bool takeKnock(float &mg, bool &counted) {
        if (!knockPending_) return false;
        knockPending_ = false;
        mg = knockMg_;
        counted = knockCounted_;
        return true;
    }

    // Feed the next 1 kHz reading (mg) and its microsecond timestamp; returns
    // true exactly once when a double-tap completes.
    bool update(float value, uint64_t nowUs) {
        history_[0] = history_[1];
        history_[1] = history_[2];
        history_[2] = history_[3];
        history_[3] = value;
        if (filled_ < 4) {
            filled_++;
            return false;
        }

        // Change over the last 2 and 3 ms; the bigger one counts. A knock
        // can spike either way depending on which way it jolts the sensor.
        float d2 = value - history_[1];
        float d3 = value - history_[0];
        float deviation = fabsf(d2) > fabsf(d3) ? d2 : d3;

        // Which way a knock first pushed the reading, relative to the last
        // calm value before it.
        if (fabsf(deviation) < kReleaseDeviationMg) {
            calmValue_ = value;
            knockSign_ = 0;
        } else if (knockSign_ == 0 && fabsf(value - calmValue_) > kDirectionMg) {
            knockSign_ = value > calmValue_ ? 1 : -1;
        }

        bool tapEvent = false;
        if (armed_ && fabsf(deviation) > kDeviationThresholdMg) {
            tapEvent = true;
            armed_ = false; // require settling down before the next tap can fire
        } else if (!armed_ && fabsf(deviation) < kReleaseDeviationMg) {
            armed_ = true;
        }

        if (!tapEvent) {
            if (haveFirstTap_ && (nowUs - firstTapUs_) > kDoubleTapWindowUs) {
                haveFirstTap_ = false; // first tap went stale, forget it
            }
            return false;
        }

        // A single knock isn't a clean spike -- the board/sensor rings for a
        // bit and can cross the thresholds more than once. Anything this
        // soon after a knock (counted or not) is the same knock settling
        // down, not a new one, and is ignored.
        if (haveLastTap_ && (nowUs - lastTapUs_) < kDebounceUs) {
            return false;
        }
        lastTapUs_ = nowUs;
        haveLastTap_ = true;

        int sign = knockSign_ != 0 ? knockSign_ : (deviation > 0.0f ? 1 : -1);
        bool rightSide = requiredSign_ == 0 || sign == requiredSign_;
        knockMg_ = sign * fabsf(deviation);
        knockCounted_ = rightSide;
        knockPending_ = true;
        if (!rightSide) {
            return false; // a knock from the wrong side: ignored, ringing and all
        }

        if (haveFirstTap_ && (nowUs - firstTapUs_) <= kDoubleTapWindowUs) {
            haveFirstTap_ = false;
            return true;
        }

        firstTapUs_ = nowUs;
        haveFirstTap_ = true;
        return false;
    }

    // Forget everything, e.g. after a gap in the sample stream (sleep), so
    // the jump across the gap isn't mistaken for a tap.
    void reset() {
        filled_ = 0;
        knockSign_ = 0;
        armed_ = true;
        haveFirstTap_ = false;
    }

private:
    static constexpr float kDeviationThresholdMg = 2200.0f; // jump within ~2-3 ms that counts as a tap
    static constexpr float kReleaseDeviationMg = 150.0f;    // must settle back this calm before the next tap can fire
    static constexpr float kDirectionMg = 700.0f;           // first departure this big from the calm reading gives a knock's direction
    static constexpr uint64_t kDoubleTapWindowUs = 400ull * 1000;
    static constexpr uint64_t kDebounceUs = 110ull * 1000;

    int requiredSign_ = 0;
    bool knockPending_ = false;
    bool knockCounted_ = false;
    float knockMg_ = 0.0f;
    float calmValue_ = 0.0f;
    int knockSign_ = 0;
    float history_[4] = {0, 0, 0, 0};
    int filled_ = 0;
    bool armed_ = true;
    bool haveFirstTap_ = false;
    uint64_t firstTapUs_ = 0;
    bool haveLastTap_ = false;
    uint64_t lastTapUs_ = 0;
};

#endif // DOUBLETAP_H
