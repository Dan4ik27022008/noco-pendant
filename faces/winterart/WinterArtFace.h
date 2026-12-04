/*****************************************************************************
* | File      	:   WinterArtFace.h
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Winter pixel art shown in turn, each fading in and out:
*                   a blinking snowman, a sparkling snowflake and a gift box
*                   with a shimmering ribbon.
******************************************************************************/
#ifndef WINTERARTFACE_H
#define WINTERARTFACE_H

#include "Face.h"
#include "FaceUtil.h"

class WinterArtFace : public Face {
public:
    WinterArtFace() = default;

    void feedImu(const ImuSample &sample) override;
    FaceFrame getFrame(uint32_t dtUs) override;

private:
    fx::Orientation orient_;
    float elapsedS_ = 0.0f;
    float t_ = 0.0f;
    int index_ = 0;
};

#endif // WINTERARTFACE_H
