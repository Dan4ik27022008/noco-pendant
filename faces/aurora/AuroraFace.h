/*****************************************************************************
* | File      	:   AuroraFace.h
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Northern lights / plasma: slow waves of emerald,
*                   turquoise and violet flowing into each other, from two
*                   layers of 2D simplex noise.
******************************************************************************/
#ifndef AURORAFACE_H
#define AURORAFACE_H

#include "Face.h"
#include "FaceUtil.h"

class AuroraFace : public Face {
public:
    AuroraFace();

    void feedImu(const ImuSample &sample) override;
    FaceFrame getFrame(uint32_t dtUs) override;

private:
    fx::Orientation orient_;
    float t_;
};

#endif // AURORAFACE_H
