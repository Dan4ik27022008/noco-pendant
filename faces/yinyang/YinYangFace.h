/*****************************************************************************
* | File      	:   YinYangFace.h
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Yin-yang, very slowly rotating, drawn analytically with
*                   anti-aliasing so the curves stay smooth while it turns.
******************************************************************************/
#ifndef YINYANGFACE_H
#define YINYANGFACE_H

#include "Face.h"
#include "FaceUtil.h"

class YinYangFace : public Face {
public:
    YinYangFace() = default;

    void feedImu(const ImuSample &sample) override;
    FaceFrame getFrame(uint32_t dtUs) override;

private:
    float angle_ = 0.0f;
};

#endif // YINYANGFACE_H
