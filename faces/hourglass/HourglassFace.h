/*****************************************************************************
* | File      	:   HourglassFace.h
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Hourglass: two bulbs joined by a narrow neck; sand grains
*                   pass the neck one at a time along gravity and pile up.
*                   Turning the pendant over sends the sand back and changes
*                   its colour.
******************************************************************************/
#ifndef HOURGLASSFACE_H
#define HOURGLASSFACE_H

#include "Face.h"
#include "FaceUtil.h"

class HourglassFace : public Face {
public:
    HourglassFace();

    void feedImu(const ImuSample &sample) override;
    FaceFrame getFrame(uint32_t dtUs) override;

private:
    static bool insideGlass(int x, int y);
    static bool inNeck(int x, int y);

    fx::SandGrid sand_;
    fx::Rng rng_;
    float gx_ = 0.0f, gy_ = -1.0f;
    float stepTimerS_ = 0.0f;
    float neckTimerS_ = 0.0f;
    int flowSign_ = 0;       // which way the sand last flowed along the glass
    int colorIndex_ = 0;
    Color sandColor_;
};

#endif // HOURGLASSFACE_H
