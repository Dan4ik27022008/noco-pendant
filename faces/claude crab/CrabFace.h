/*****************************************************************************
* | File      	:   CrabFace.h
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Gemini AI code generation
* | License     :   MIT
* | Function    :   Header for interactive animated Clawd crab face with
*                   IMU tilt walking, auto-rotation, and 22 idle animations.
******************************************************************************/

#pragma once

#include "Face.h"
#include <cstdint>

class CrabFace : public Face {
public:
    enum class State : uint8_t {
        Idle = 0,
        // Random themed animations
        Thinking,
        Coding,
        GitPush,
        BugHunt,
        Terminal,
        Reading,
        Compacting,
        Music,
        CoffeeBreak,
        Workout,
        Dance,
        Eureka,
        Juggling,
        PingPong,
        RainyDay,
        RocketLaunch,
        MatrixRain,
        Scanning,
        LaserFocus,
        MagicTrick,
        HeartLove,
        FireBreath,
        // System / conditional states
        SnoozeYawn,
        Celebrate,
        Sleeping
    };

    CrabFace();

    void feedImu(const ImuSample &sample) override;
    bool usesGyro() const override { return true; } // gyro wakes the crab
    FaceFrame getFrame(uint32_t dtUs) override;

private:
    static constexpr uint8_t kMaxRecentHistory = 8;

    State state_ = State::Idle;
    float stateTimer_ = 7.5f;
    uint32_t rngState_ = 0x9E3779B9u;
    uint8_t recentHistory_[kMaxRecentHistory] = {};
    uint8_t historyCount_ = 0;
    bool imuSeeded_ = false;

    float idleTime_ = 0.0f;
    bool yawnedBeforeSleep_ = false;

    float timeSec_ = 0.0f;
    float animPhase_ = 0.0f;
    float blinkTimer_ = 2.2f;
    float blinkRemaining_ = 0.0f;
    bool doubleBlinkQueued_ = false;
    bool secondBlinkPending_ = false;

    float celebrateCooldown_ = 2.5f;
    float rotateHopTimer_ = 0.0f;

    // 0: USB up, 1: USB right (90° CW), 2: USB down (180°), 3: USB left (90° CCW)
    int rotation_ = 0;
    float gx_ = -1.0f;
    float gy_ = 0.0f;
    float gz_ = 0.0f;

    int offsetX_ = 0;
    float moveAccum_ = 0.0f;

    bool hasPrevOrient_ = false;
    float prevOrient_[3] = {0.0f, 0.0f, 0.0f};

    uint32_t nextRand();
    float randRange(float minVal, float maxVal);
    void wakeUp(float nextAnimDelay);
    void pickNextRandomAnimation();
    void enterState(State next, float duration);
    void updateRotation();
    float getLocalTiltX() const;
    void setPixelRotated(FaceFrame &frame, int lx, int ly, const Color &c) const;
};