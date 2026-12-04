/*****************************************************************************
* | File      	:   SkullFace.h
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Pixel-art skull: eye sockets that slowly glow red and a
*                   jaw that chatters every now and then.
******************************************************************************/
#ifndef SKULLFACE_H
#define SKULLFACE_H

#include "Face.h"
#include "FaceUtil.h"

class SkullFace : public Face {
public:
    SkullFace();

    void feedImu(const ImuSample &sample) override;
    FaceFrame getFrame(uint32_t dtUs) override;

private:
    fx::Rng rng_;
    fx::Orientation orient_;
    float t_ = 0.0f;
    float nextChatterS_ = 5.0f;
    float chatterS_ = -1.0f;   // >= 0 while the jaw is chattering
};

#endif // SKULLFACE_H
