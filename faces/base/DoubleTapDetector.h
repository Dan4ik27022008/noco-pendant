/*****************************************************************************
* | File      	:   DoubleTapDetector.h
* | Author      :   poconoco, https://www.youtube.com/@nocomake
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Double-tap gesture detector from the accelerometer.
******************************************************************************/
#ifndef DOUBLETAP_H
#define DOUBLETAP_H

#include <cmath>
#include <cstdint>

// Detects a double tap on the screen from the accelerometer's 1 kHz stream
// (feed it every sample, QMI8658_stream_*). Tuned on real recordings of this
// pendant (tools/imu-recorder): screen double-taps in the hand and worn,
// gentle ones, single taps, knocks on the back, shaking, walking, handling.
//
// What those recordings showed, and what each rule below is for:
//  - A knock is a sudden jump in Z (the face normal): over ~2-3 ms. Gentle
//    taps jump 800-2800 mg, firm ones 4000-16000 mg.
//  - Taps start from stillness: in the ~35 ms before a tap the readings
//    barely move (all three axes together: 2-40 mg per sample), while
//    shaking, walking and swinging are already moving (100-650). So a knock
//    only counts if it came out of calm -- this is what lets the threshold
//    be low enough for gentle taps without shaking setting it off. The
//    second tap of a pair is allowed more motion, since the pendant is
//    still ringing and swinging from the first one.
//  - A tap on the screen shoves the board one way along Z, a knock on the
//    back the other: the first big departure from the calm reading gave the
//    side right for every one of the 60 recorded taps and knocks.
//  - The two taps of a double tap were 150-255 ms apart. A single firm tap
//    can be followed by a small aftershock ~340 ms later, so the two taps
//    must also be of comparable strength (within 4x of each other).
class DoubleTapDetector {
public:
    // +1 / -1: only knocks whose first jolt is positive / negative count;
    // 0: either side counts.
    void setRequiredSign(int sign) { requiredSign_ = sign; }

    // Why a knock did or didn't count (for logging and tuning).
    enum Verdict : int {
        kCounted = 0,     // a tap on the right side, out of calm
        kWrongSide = 1,   // a knock on the other side
        kNotCalm = 2,     // the pendant was already moving (shake, walk, swing)
        kTooWeak = 3,     // much weaker than the first tap: an aftershock
    };

    // The last knock seen, for logging: its peak jump in mg, signed by the
    // side it came from, and the verdict. Returns false if none since the
    // last call.
    bool takeKnock(float &mg, int &verdict, float &calmness) {
        if (!knockPending_) return false;
        knockPending_ = false;
        mg = reportMg_;
        verdict = reportVerdict_;
        calmness = reportActivity_;
        return true;
    }

    // Feed the next 1 kHz reading (mg, all three axes) and its microsecond
    // timestamp; returns true exactly once when a double-tap completes.
    bool update(float x, float y, float z, uint64_t nowUs) {
        for (int i = 0; i < 3; i++) {
            hx_[i] = hx_[i + 1];
            hy_[i] = hy_[i + 1];
            hz_[i] = hz_[i + 1];
        }
        hx_[3] = x;
        hy_[3] = y;
        hz_[3] = z;
        if (filled_ < 4) {
            filled_++;
            calm_ = z;
            return false;
        }

        float jx = jump(hx_), jy = jump(hy_), jz = jump(hz_);

        // Background motion: a running average of how much all three axes
        // move per sample, taken 4 samples late so a knock starting now
        // doesn't count as motion before itself.
        float act = fabsf(jx) + fabsf(jy) + fabsf(jz);
        float delayed = actDelay_[actPos_];
        actDelay_[actPos_] = act;
        actPos_ = (actPos_ + 1) & 3;
        activity_ += (delayed - activity_) * kActivityAlpha;

        // Calm reading to measure a knock's first departure from.
        if (fabsf(jz) < kReleaseMg && !knockActive_) calm_ = z;

        bool result = false;

        if (knockActive_) {
            float a = fabsf(jz);
            if (a > knockPeak_) knockPeak_ = a;
            if (knockSign_ == 0 && fabsf(z - calm_) > kDirectionMg) knockSign_ = z > calm_ ? 1 : -1;
            if (nowUs - knockStartUs_ >= kKnockEvalUs) {
                knockActive_ = false;
                result = finishKnock();
            }
        } else if (fabsf(jz) > kThresholdMg && (!haveLastKnock_ || nowUs - lastKnockUs_ >= kDebounceUs)) {
            // A new knock. Its size and side are settled over the next few
            // milliseconds (the peak comes after the threshold crossing).
            knockActive_ = true;
            knockStartUs_ = nowUs;
            lastKnockUs_ = nowUs;
            haveLastKnock_ = true;
            knockPeak_ = fabsf(jz);
            knockActivity_ = activity_;
            knockSign_ = fabsf(z - calm_) > kDirectionMg ? (z > calm_ ? 1 : -1) : 0;
            knockFallbackSign_ = jz > 0.0f ? 1 : -1;
        }

        if (haveFirstTap_ && nowUs - firstTapUs_ > kDoubleTapWindowUs) {
            haveFirstTap_ = false; // first tap went stale
        }
        return result;
    }

    // Forget everything, e.g. after a gap in the sample stream (sleep), so
    // the jump across the gap isn't mistaken for a tap.
    void reset() {
        filled_ = 0;
        knockActive_ = false;
        haveFirstTap_ = false;
        haveLastKnock_ = false;
        activity_ = 0.0f;
        for (float &a : actDelay_) a = 0.0f;
    }

private:
    // Tuned on recordings (see above); all in mg unless noted.
    static constexpr float kThresholdMg = 600.0f;      // jump within ~2-3 ms that makes a knock (gentle taps: 800+)
    static constexpr float kCalmFirstMg = 40.0f;       // max background motion before a first tap (taps: <=22)
    static constexpr float kCalmSecondMg = 100.0f;     // ...before the second: still ringing from the first (taps: <=64; shaking/walking: >=116)
    static constexpr float kDirectionMg = 350.0f;      // first departure this big from the calm reading gives the side
    static constexpr float kReleaseMg = 150.0f;        // "calm" for tracking the reading a knock departs from
    static constexpr float kStrengthRatio = 0.25f;     // second tap at least this fraction of the first (and vice versa)
    static constexpr float kActivityAlpha = 1.0f / 32; // background motion averages over ~32 samples (~30 ms)
    static constexpr uint64_t kKnockEvalUs = 8000;     // settle a knock's peak and side over this long
    static constexpr uint64_t kDebounceUs = 110000;    // ringing after a knock isn't a new knock
    static constexpr uint64_t kDoubleTapWindowUs = 400000;

    // Largest change over the last 2 and 3 samples.
    static float jump(const float h[4]) {
        float d2 = h[3] - h[1];
        float d3 = h[3] - h[0];
        return fabsf(d2) > fabsf(d3) ? d2 : d3;
    }

    bool finishKnock() {
        int sign = knockSign_ != 0 ? knockSign_ : knockFallbackSign_;
        int verdict;
        bool isDouble = false;
        if (requiredSign_ != 0 && sign != requiredSign_) {
            verdict = kWrongSide;
        } else if (knockActivity_ > (haveFirstTap_ ? kCalmSecondMg : kCalmFirstMg)) {
            verdict = kNotCalm;
        } else if (haveFirstTap_ && knockPeak_ < firstTapPeak_ * kStrengthRatio) {
            verdict = kTooWeak; // keep waiting for a real second tap
        } else {
            verdict = kCounted;
            if (haveFirstTap_ && firstTapPeak_ >= knockPeak_ * kStrengthRatio) {
                haveFirstTap_ = false;
                isDouble = true;
            } else {
                // First tap of a pair (or the earlier one was just a weak
                // bump compared with this: start over from this one).
                haveFirstTap_ = true;
                firstTapUs_ = knockStartUs_;
                firstTapPeak_ = knockPeak_;
            }
        }
        reportMg_ = sign * knockPeak_;
        reportVerdict_ = verdict;
        reportActivity_ = knockActivity_;
        knockPending_ = true;
        return isDouble;
    }

    int requiredSign_ = 0;

    float hx_[4] = {}, hy_[4] = {}, hz_[4] = {};
    int filled_ = 0;
    float actDelay_[4] = {};
    int actPos_ = 0;
    float activity_ = 0.0f;
    float calm_ = 0.0f;

    bool knockActive_ = false;
    uint64_t knockStartUs_ = 0;
    float knockPeak_ = 0.0f;
    float knockActivity_ = 0.0f;
    int knockSign_ = 0;
    int knockFallbackSign_ = 0;
    bool haveLastKnock_ = false;
    uint64_t lastKnockUs_ = 0;

    bool haveFirstTap_ = false;
    uint64_t firstTapUs_ = 0;
    float firstTapPeak_ = 0.0f;

    bool knockPending_ = false;
    float reportMg_ = 0.0f;
    int reportVerdict_ = 0;
    float reportActivity_ = 0.0f;
};

#endif // DOUBLETAP_H
