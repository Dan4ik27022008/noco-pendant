/*****************************************************************************
* | File      	:   MoodRingFace.h
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Mood ring: a softly breathing ring whose colour follows
*                   the RP2350's internal temperature sensor -- icy blue in
*                   the cold, amber and coral when warmed in a hand. Shake
*                   it to see the temperature in degrees.
******************************************************************************/
#ifndef MOODRINGFACE_H
#define MOODRINGFACE_H

#include "Face.h"
#include "FaceUtil.h"

class MoodRingFace : public Face {
public:
    MoodRingFace();
    ~MoodRingFace() override;

    void feedImu(const ImuSample &sample) override;
    FaceFrame getFrame(uint32_t dtUs) override;

private:
    fx::MotionMeter motion_;
    fx::Orientation orient_;
    ImuSample sample_{};
    float tempC_ = 20.0f;       // smoothed
    bool haveTemp_ = false;
    float sampleTimerS_ = 1.0f;  // first reading straight away
    float t_ = 0.0f;
    float showDigitsS_ = 0.0f;
};

#endif // MOODRINGFACE_H
