/*****************************************************************************
* | File      	:   CrabFace.cpp
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Gemini AI code generation
* | License     :   MIT
* | Function    :   Implementation of animated Clawd crab face, IMU tilt
*                   physics, screen orientation handling, and sleep states.
******************************************************************************/

#include "CrabFace.h"
#include "pico/time.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>

namespace {
    // =========================================================================
    // 1. ANIMATION SELECTION (comment out with // the lines you want to remove)
    // =========================================================================
    constexpr std::initializer_list<CrabFace::State> kEnabledAnimations = {
        CrabFace::State::Thinking,      // Thinking (Clauding...) with a spinner
        CrabFace::State::Coding,        // Fast typing and lines of code above
        CrabFace::State::GitPush,       // Deploying a commit package to the cloud
        CrabFace::State::BugHunt,       // Hunting a bug above
        CrabFace::State::Terminal,      // Console ">_" with a blinking cursor
        CrabFace::State::Reading,       // Reading a documentation page
        CrabFace::State::Compacting,    // Context compaction wave
        CrabFace::State::Music,         // Lo-fi headphones and notes
        CrabFace::State::CoffeeBreak,   // Steaming cup of coffee
        CrabFace::State::Workout,       // Workout with a barbell and squats
        CrabFace::State::Dance,         // Dancing to a 4-band equalizer
        CrabFace::State::Eureka,        // Idea! Golden exclamation mark and a hop
        CrabFace::State::Juggling,      // Juggling three colored balls
        CrabFace::State::PingPong,      // Ping-pong with a golden ball
        CrabFace::State::RainyDay,      // Rain and an umbrella overhead
        CrabFace::State::RocketLaunch,  // Rocket launch
        CrabFace::State::MatrixRain,    // Green "Matrix" digital rain
        CrabFace::State::Scanning,      // Radar search for matches in the code
        CrabFace::State::LaserFocus,    // Turquoise eyes and building a block
        CrabFace::State::MagicTrick,    // Magic trick turning a ball into sparks
        CrabFace::State::HeartLove,     // Pulsing heart and a blush
        CrabFace::State::FireBreath,    // Fiery sparks from overheating
    };

    // =========================================================================
    // 2. CRAB SLEEP ANIMATION TIMERS (in the normal position)
    // =========================================================================
    // After how many seconds without movement the crab yawns and falls asleep:
    // 120.0f = 2 minutes, 150.0f = 2.5 minutes, 180.0f = 3 minutes.
    constexpr float kCrabSleepAfterSec  = 150.0f;

    // Fireworks on shaking (works while the pendant is on)
    constexpr bool  kEnableShakeFirework  = true;  // false = no fireworks
    constexpr float kCelebrateCooldownSec = 10.0f; // pause between fireworks (seconds)

    // Any rotation faster than this (degrees/s) counts as movement and wakes
    // the crab. The gyro doesn't depend on the frame rate, unlike the
    // orientation difference between two consecutive samples.
    constexpr float kWakeGyroDps = 45.0f;

    // =========================================================================
    // 3. HOW TO SET COLORS: Color{R, G, B}
    // =========================================================================
    // In main.cpp each channel is multiplied by kBrightness (0.3f by default)
    // and turned into an integer LED level (0..255) by dithering.
    //
    // THE MAIN RULE AGAINST FLICKER:
    // Any active (non-zero) channel must be >= 3.4f!
    // Why: 3.4f * 0.3f = 1.02 (>= 1.0), so the LED is lit steadily every frame.
    // With 1.0f (1.0 * 0.3 = 0.3) the LED would only be on in 30% of frames
    // and visibly flicker.
    //
    // CHEAT SHEET OF COMMON COLORS (at kBrightness = 0.3f):
    //   Red:           Color{10.0f, 0.0f,  0.0f}
    //   Orange:        Color{10.0f, 3.4f,  0.0f}  (Claude's brand color)
    //   Yellow:        Color{10.0f, 7.2f,  0.0f}
    //   Green:         Color{0.0f,  8.5f,  0.0f}
    //   Turquoise:     Color{0.0f,  7.2f, 10.0f}
    //   Blue:          Color{0.0f,  3.6f, 10.0f}
    //   Purple:        Color{7.2f,  0.0f, 10.0f}
    //   Pink:          Color{10.5f, 3.4f,  4.8f}
    //   White:         Color{8.5f,  8.5f,  8.5f}
    //   Off:           Color{0.0f,  0.0f,  0.0f}
    // =========================================================================
    constexpr Color kCrabBody{10.0f, 3.4f, 0.0f};      // crab body
    constexpr Color kCrabClaw{11.0f, 4.2f, 0.0f};      // claws (slightly brighter)
    constexpr Color kCrabLeg{7.5f, 3.4f, 0.0f};        // legs
    constexpr Color kCrabBlush{10.0f, 3.4f, 3.8f};     // blush

    constexpr Color kSparkCoral{10.0f, 3.6f, 0.0f};
    constexpr Color kSparkGold{10.0f, 7.2f, 0.0f};
    constexpr Color kSparkCyan{0.0f, 7.2f, 10.0f};
    constexpr Color kCodeGreen{0.0f, 8.2f, 3.5f};
    constexpr Color kCodeDimGreen{0.0f, 4.2f, 0.0f};
    constexpr Color kCodePurple{7.2f, 0.0f, 10.0f};
    constexpr Color kBugRed{10.0f, 0.0f, 3.5f};
    constexpr Color kHeartPink{10.5f, 3.4f, 4.8f};
    constexpr Color kCoffeeBrown{8.0f, 3.6f, 0.0f};
    constexpr Color kSteamWhite{6.5f, 6.5f, 7.5f};
    constexpr Color kCursorWhite{8.5f, 8.5f, 8.5f};
    constexpr Color kHeadphoneCyan{0.0f, 6.5f, 9.5f};
    constexpr Color kRainBlue{0.0f, 4.0f, 9.5f};
    constexpr Color kSleepBlue{0.0f, 3.6f, 8.5f};
    constexpr Color kBlack{0.0f, 0.0f, 0.0f};
}

CrabFace::CrabFace() {
    uint64_t t = time_us_64();
    rngState_ ^= static_cast<uint32_t>(t ^ (t >> 32));
    if (rngState_ == 0) {
        rngState_ = 0x6D2B79F5u;
    }
}

uint32_t CrabFace::nextRand() {
    uint32_t x = rngState_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rngState_ = x;
    return x;
}

float CrabFace::randRange(float minVal, float maxVal) {
    float norm = static_cast<float>(nextRand() & 0xFFFFu) / 65535.0f;
    return minVal + norm * (maxVal - minVal);
}

void CrabFace::enterState(State next, float duration) {
    state_ = next;
    stateTimer_ = duration;
    animPhase_ = 0.0f;
}

void CrabFace::wakeUp(float nextAnimDelay) {
    idleTime_ = 0.0f;
    yawnedBeforeSleep_ = false;
    if (state_ == State::Sleeping || state_ == State::SnoozeYawn) {
        enterState(State::Idle, nextAnimDelay);
        blinkRemaining_ = 0.14f;
        doubleBlinkQueued_ = true;   // sleepy double blink after waking up
        rotateHopTimer_ = 0.3f;      // startled hop
    }
}

void CrabFace::pickNextRandomAnimation() {
    constexpr size_t kTotal = kEnabledAnimations.size();
    if constexpr (kTotal == 0) {
        enterState(State::Idle, randRange(8.0f, 16.0f));
        return;
    } else {
        const State *anims = kEnabledAnimations.begin();
        size_t historyLimit = (kTotal > 1)
            ? std::min<size_t>(kMaxRecentHistory, kTotal - 1)
            : 0;

        std::array<uint8_t, kTotal> candidates{};
        size_t candidateCount = 0;

        for (size_t i = 0; i < kTotal; ++i) {
            bool isRecent = false;
            for (size_t h = 0; h < historyCount_ && h < historyLimit; ++h) {
                if (recentHistory_[h] == i) {
                    isRecent = true;
                    break;
                }
            }
            if (!isRecent) {
                candidates[candidateCount++] = static_cast<uint8_t>(i);
            }
        }

        uint8_t chosenIdx = (candidateCount > 0)
            ? candidates[nextRand() % candidateCount]
            : static_cast<uint8_t>(nextRand() % kTotal);

        if (historyLimit > 0) {
            size_t newCount = std::min<size_t>(historyCount_ + 1, historyLimit);
            for (size_t h = newCount - 1; h > 0; --h) {
                recentHistory_[h] = recentHistory_[h - 1];
            }
            recentHistory_[0] = chosenIdx;
            historyCount_ = static_cast<uint8_t>(newCount);
        }

        State chosenState = anims[chosenIdx];
        float duration = randRange(2.8f, 4.0f);
        if (chosenState == State::Eureka || chosenState == State::FireBreath) {
            duration = randRange(2.0f, 2.6f);
        }
        enterState(chosenState, duration);
    }
}

void CrabFace::updateRotation() {
    float gravX = gy_;
    float gravY = -gx_;

    float planarMag = std::sqrt(gravX * gravX + gravY * gravY);
    if (planarMag < 0.38f) {
        return;
    }

    float absX = std::fabs(gravX);
    float absY = std::fabs(gravY);

    constexpr float kHysteresis = 0.22f;
    int candidate = rotation_;

    if (absY > absX + kHysteresis) {
        candidate = (gravY >= 0.0f) ? 0 : 2;
    } else if (absX > absY + kHysteresis) {
        candidate = (gravX >= 0.0f) ? 1 : 3;
    }

    if (candidate != rotation_) {
        rotation_ = candidate;
        offsetX_ = 0;
        moveAccum_ = 0.0f;
        rotateHopTimer_ = 0.22f;
        blinkRemaining_ = 0.12f;
        wakeUp(randRange(7.0f, 12.0f));
    }
}

float CrabFace::getLocalTiltX() const {
    float gravX = gy_;
    float gravY = -gx_;

    switch (rotation_) {
        case 0: return gravX;   // USB up
        case 1: return -gravY;  // USB right (90° CW)
        case 2: return -gravX;  // USB down (180°)
        case 3: return gravY;   // USB left (90° CCW)
        default: return gravX;
    }
}

void CrabFace::setPixelRotated(FaceFrame &frame, int lx, int ly, const Color &c) const {
    if (lx < 0 || lx >= FACE_WIDTH || ly < 0 || ly >= FACE_HEIGHT) {
        return;
    }

    int sx = lx;
    int sy = ly;
    switch (rotation_) {
        case 0: sx = lx;                     sy = ly;                      break;
        case 1: sx = ly;                     sy = (FACE_WIDTH - 1) - lx;   break;
        case 2: sx = (FACE_WIDTH - 1) - lx;  sy = (FACE_HEIGHT - 1) - ly;  break;
        case 3: sx = (FACE_HEIGHT - 1) - ly; sy = lx;                      break;
    }

    if (sx >= 0 && sx < FACE_WIDTH && sy >= 0 && sy < FACE_HEIGHT) {
        frame.pixels[sy][sx] = c;
    }
}

void CrabFace::feedImu(const ImuSample &sample) {
    gx_ = sample.orientation[0];
    gy_ = sample.orientation[1];
    gz_ = sample.orientation[2];

    if (!imuSeeded_) {
        uint32_t noise = static_cast<uint32_t>(std::fabs(sample.accel[0] * 100000.0f))
                       ^ (static_cast<uint32_t>(std::fabs(sample.gyro[1] * 100000.0f)) << 11)
                       ^ static_cast<uint32_t>(time_us_64());
        rngState_ ^= (noise != 0) ? noise : 0xA5A5A5A5u;
        imuSeeded_ = true;
    }

    updateRotation();

    float gyroMag = std::sqrt(sample.gyro[0] * sample.gyro[0]
                            + sample.gyro[1] * sample.gyro[1]
                            + sample.gyro[2] * sample.gyro[2]);
    if (gyroMag > kWakeGyroDps) {
        wakeUp(randRange(7.5f, 13.0f));
    }

    if (hasPrevOrient_) {
        float dx = gx_ - prevOrient_[0];
        float dy = gy_ - prevOrient_[1];
        float dz = gz_ - prevOrient_[2];
        float jerk = std::sqrt(dx * dx + dy * dy + dz * dz);

        if (jerk > 0.07f) {
            wakeUp(randRange(7.5f, 13.0f));
        }

        if constexpr (kEnableShakeFirework) {
            if (jerk > 0.62f && celebrateCooldown_ <= 0.0f && state_ != State::Celebrate) {
                enterState(State::Celebrate, 1.8f);
                celebrateCooldown_ = kCelebrateCooldownSec;
            }
        }
    }

    prevOrient_[0] = gx_;
    prevOrient_[1] = gy_;
    prevOrient_[2] = gz_;
    hasPrevOrient_ = true;
}

FaceFrame CrabFace::getFrame(uint32_t dtUs) {
    float dt = static_cast<float>(dtUs) / 1000000.0f;
    timeSec_ += dt;

    if (celebrateCooldown_ > 0.0f && state_ != State::Celebrate) {
        celebrateCooldown_ -= dt;
    }
    if (rotateHopTimer_ > 0.0f) {
        rotateHopTimer_ -= dt;
    }

    float localTiltX = getLocalTiltX();
    bool tilting = std::fabs(localTiltX) > 0.28f;

    if (tilting) {
        wakeUp(randRange(8.0f, 14.0f));
    } else {
        idleTime_ += dt;
    }

    // The crab visibly falls asleep after 2.5 min (kCrabSleepAfterSec) without movement
    float yawnThreshold = kCrabSleepAfterSec - 2.6f;
    if (state_ != State::Sleeping && state_ != State::SnoozeYawn && !tilting) {
        if (!yawnedBeforeSleep_ && idleTime_ >= yawnThreshold) {
            yawnedBeforeSleep_ = true;
            enterState(State::SnoozeYawn, 2.6f);
        } else if (idleTime_ >= kCrabSleepAfterSec) {
            enterState(State::Sleeping, 999.0f);
        }
    }

    // State change timer (special animations start every 8..16 seconds)
    if (state_ != State::Sleeping) {
        stateTimer_ -= dt;
        if (stateTimer_ <= 0.0f) {
            if (state_ == State::SnoozeYawn) {
                enterState(State::Sleeping, 999.0f);
            } else if (state_ == State::Idle) {
                if (!tilting) {
                    pickNextRandomAnimation();
                } else {
                    stateTimer_ = randRange(5.0f, 9.0f);
                }
            } else {
                enterState(State::Idle, randRange(8.0f, 16.0f));
            }
        }
    }

    // Periodic blinking (single and an occasional double)
    if (state_ == State::Sleeping) {
        blinkRemaining_ = 1.0f;
    } else if (blinkRemaining_ > 0.0f) {
        blinkRemaining_ -= dt;
        if (blinkRemaining_ <= 0.0f && doubleBlinkQueued_) {
            // Second blink of a double: after it comes the normal pause, with no
            // chance of starting another double (it used to chain).
            doubleBlinkQueued_ = false;
            blinkTimer_ = 0.14f;
            secondBlinkPending_ = true;
        }
    } else {
        blinkTimer_ -= dt;
        if (blinkTimer_ <= 0.0f) {
            blinkRemaining_ = 0.14f;
            if (secondBlinkPending_) {
                secondBlinkPending_ = false;
                blinkTimer_ = randRange(2.2f, 4.2f);
            } else if ((nextRand() % 3) == 0) {
                doubleBlinkQueued_ = true;
                blinkTimer_ = randRange(2.2f, 4.2f);
            } else {
                blinkTimer_ = randRange(2.2f, 4.2f);
            }
        }
    }

    // Horizontal movement when tilted or while dancing
    if (tilting && state_ != State::Sleeping) {
        moveAccum_ += localTiltX * dt * 4.2f;
        if (moveAccum_ >= 1.0f) {
            if (offsetX_ < 1) offsetX_++;
            moveAccum_ = 0.0f;
        } else if (moveAccum_ <= -1.0f) {
            if (offsetX_ > -1) offsetX_--;
            moveAccum_ = 0.0f;
        }
        animPhase_ += dt * 10.0f;
    } else if (state_ == State::Dance) {
        animPhase_ += dt * 7.5f;
        int beat = static_cast<int>(animPhase_) % 4;
        offsetX_ = (beat == 1) ? 1 : ((beat == 3) ? -1 : 0);
    } else {
        moveAccum_ += static_cast<float>(-offsetX_) * dt * 2.0f;
        if (std::fabs(moveAccum_) >= 1.0f) {
            offsetX_ += (moveAccum_ > 0.0f) ? 1 : -1;
            moveAccum_ = 0.0f;
        }
        float speed = 2.0f;
        switch (state_) {
            case State::Coding:       speed = 12.0f; break;
            case State::FireBreath:   speed = 11.0f; break;
            case State::Celebrate:    speed = 9.0f;  break;
            case State::Juggling:     speed = 8.5f;  break;
            case State::Compacting:
            case State::BugHunt:
            case State::MatrixRain:   speed = 8.0f;  break;
            case State::PingPong:
            case State::Scanning:     speed = 7.5f;  break;
            case State::GitPush:
            case State::Workout:
            case State::LaserFocus:   speed = 6.5f;  break;
            case State::Music:
            case State::RocketLaunch:
            case State::MagicTrick:   speed = 6.0f;  break;
            case State::Thinking:
            case State::Terminal:
            case State::Reading:
            case State::RainyDay:     speed = 5.0f;  break;
            case State::HeartLove:    speed = 4.5f;  break;
            case State::SnoozeYawn:   speed = 3.0f;  break;
            case State::Sleeping:     speed = 0.8f;  break;  // slow sleepy breathing
            default:                  speed = 2.0f;  break;
        }
        animPhase_ += dt * speed;
    }

    FaceFrame frame{};  // value-init: all pixels are already black

    int step = static_cast<int>(animPhase_);
    bool stepAlt = (step % 2) == 1;

    // Vertical body position
    int baseY = 3;
    if (rotateHopTimer_ > 0.0f) {
        baseY = 2;
    } else if (state_ == State::Celebrate && stepAlt) {
        baseY = 2;
    } else if (state_ == State::Thinking && stateTimer_ < 0.45f) {
        baseY = 2;
    } else if (state_ == State::Eureka && stateTimer_ > 1.3f) {
        baseY = 2;
    } else if (state_ == State::Dance && !stepAlt) {
        baseY = 2;
    } else if (state_ == State::Music && stepAlt) {
        baseY = 2;
    } else if (state_ == State::Workout && stepAlt) {
        baseY = 4;
    } else if (state_ == State::Sleeping) {
        baseY = stepAlt ? 4 : 3;
    }

    // 1. Clawd's main body (6x3 pixels)
    for (int bx = 1; bx <= 6; ++bx) {
        for (int by = 0; by < 3; ++by) {
            setPixelRotated(frame, offsetX_ + bx, baseY + by, kCrabBody);
        }
    }

    // 2. Eyes and expressions (rows baseY + 1..2)
    if (state_ == State::Celebrate || state_ == State::CoffeeBreak || state_ == State::HeartLove) {
        setPixelRotated(frame, offsetX_ + 2, baseY + 1, kBlack);
        setPixelRotated(frame, offsetX_ + 5, baseY + 1, kBlack);
        if (state_ == State::Celebrate || state_ == State::HeartLove) {
            setPixelRotated(frame, offsetX_ + 1, baseY + 2, kCrabBlush);
            setPixelRotated(frame, offsetX_ + 6, baseY + 2, kCrabBlush);
        }
    } else if (state_ == State::SnoozeYawn) {
        if (stateTimer_ > 0.65f) {
            setPixelRotated(frame, offsetX_ + 3, baseY + 2, kBlack);
            setPixelRotated(frame, offsetX_ + 4, baseY + 2, kBlack);
        }
    } else if (state_ == State::LaserFocus) {
        setPixelRotated(frame, offsetX_ + 2, baseY + 1, kSparkCyan);
        setPixelRotated(frame, offsetX_ + 5, baseY + 1, kSparkCyan);
    } else if (state_ == State::Music && stepAlt) {
        setPixelRotated(frame, offsetX_ + 5, baseY + 1, kBlack);
    } else if (blinkRemaining_ <= 0.0f) {
        int eyeShift = 0;
        if (tilting) {
            eyeShift = (localTiltX > 0.35f) ? 1 : ((localTiltX < -0.35f) ? -1 : 0);
        } else if (state_ == State::Coding || state_ == State::Reading || state_ == State::Scanning) {
            eyeShift = ((step / 2) % 3) - 1;
        } else if (state_ == State::BugHunt) {
            int bugX = (step % 6) + 1;
            eyeShift = (bugX > 4) ? 1 : ((bugX < 3) ? -1 : 0);
        } else if (state_ == State::PingPong) {
            int ballX = (step % 6) + 1;
            eyeShift = (ballX > 4) ? 1 : ((ballX < 3) ? -1 : 0);
        } else if (state_ == State::Juggling) {
            eyeShift = stepAlt ? 1 : -1;
        } else if (state_ == State::Idle) {
            int lookCycle = static_cast<int>(timeSec_ * 0.7f) % 6;
            if (lookCycle == 1) eyeShift = -1;
            else if (lookCycle == 4) eyeShift = 1;
        }

        if (eyeShift > 0) {
            setPixelRotated(frame, offsetX_ + 3, baseY + 1, kBlack);
            setPixelRotated(frame, offsetX_ + 6, baseY + 1, kBlack);
        } else if (eyeShift < 0) {
            setPixelRotated(frame, offsetX_ + 1, baseY + 1, kBlack);
            setPixelRotated(frame, offsetX_ + 4, baseY + 1, kBlack);
        } else {
            setPixelRotated(frame, offsetX_ + 2, baseY + 1, kBlack);
            setPixelRotated(frame, offsetX_ + 5, baseY + 1, kBlack);
        }
    } else if (state_ == State::Sleeping) {
        // Sleepy eyes: one row lower, so the sleeping crab isn't a solid
        // orange block. Normal blinking is as before.
        setPixelRotated(frame, offsetX_ + 2, baseY + 2, kBlack);
        setPixelRotated(frame, offsetX_ + 5, baseY + 2, kBlack);
    }

    // 3. Claws:
    // lx = 0 (left on screen) is the crab's right claw
    // lx = 7 (right on screen) is the crab's left claw
    int crabRightClawY = baseY + 1;
    int crabLeftClawY = baseY + 1;

    if (state_ == State::Celebrate || state_ == State::GitPush || state_ == State::HeartLove) {
        crabRightClawY = baseY - 1;
        crabLeftClawY = baseY - 1;
    } else if (state_ == State::SnoozeYawn) {
        crabRightClawY = (stateTimer_ > 0.65f) ? baseY - 1 : baseY + 1;
        crabLeftClawY = (stateTimer_ > 0.65f) ? baseY - 1 : baseY + 1;
    } else if (state_ == State::Eureka || state_ == State::RainyDay) {
        crabRightClawY = baseY - 1;
    } else if (state_ == State::Workout) {
        crabRightClawY = stepAlt ? baseY - 1 : baseY + 1;
        crabLeftClawY = stepAlt ? baseY - 1 : baseY + 1;
    } else if (state_ == State::Coding || state_ == State::Dance || state_ == State::Juggling || state_ == State::MagicTrick) {
        crabRightClawY = stepAlt ? baseY - 1 : baseY + 1;
        crabLeftClawY = stepAlt ? baseY + 1 : baseY - 1;
    } else if (state_ == State::PingPong) {
        int cycle = step % 10;
        if (cycle == 0 || cycle == 9) crabRightClawY = baseY - 1;
        if (cycle == 4 || cycle == 5) crabLeftClawY = baseY - 1;
    } else if (state_ == State::Thinking || state_ == State::Scanning) {
        crabRightClawY = baseY;
    } else if (state_ == State::Terminal) {
        crabLeftClawY = (step % 4 == 0) ? baseY : baseY + 1;
    } else if (state_ == State::BugHunt && stateTimer_ < 0.6f) {
        crabRightClawY = baseY - 1;
        crabLeftClawY = baseY - 1;
    } else if (state_ == State::CoffeeBreak) {
        crabRightClawY = baseY;
    } else if (tilting) {
        crabRightClawY = stepAlt ? baseY : baseY + 1;
        crabLeftClawY = stepAlt ? baseY + 1 : baseY;
    } else if (state_ == State::Idle && (static_cast<int>(timeSec_) % 6 == 0)) {
        crabLeftClawY = stepAlt ? baseY : baseY + 1;
    }
    setPixelRotated(frame, offsetX_ + 0, crabRightClawY, kCrabClaw);
    setPixelRotated(frame, offsetX_ + 7, crabLeftClawY, kCrabClaw);

    // 4. Four legs below: ▘▘ ▝▝
    int legY = baseY + 3;
    if (tilting || state_ == State::Dance) {
        if (!stepAlt) {
            setPixelRotated(frame, offsetX_ + 1, legY, kCrabLeg);
            setPixelRotated(frame, offsetX_ + 3, legY, kCrabLeg);
            setPixelRotated(frame, offsetX_ + 4, legY, kCrabLeg);
            setPixelRotated(frame, offsetX_ + 6, legY, kCrabLeg);
        } else {
            setPixelRotated(frame, offsetX_ + 2, legY, kCrabLeg);
            setPixelRotated(frame, offsetX_ + 3, legY, kCrabLeg);
            setPixelRotated(frame, offsetX_ + 4, legY, kCrabLeg);
            setPixelRotated(frame, offsetX_ + 5, legY, kCrabLeg);
        }
    } else {
        setPixelRotated(frame, offsetX_ + 1, legY, kCrabLeg);
        setPixelRotated(frame, offsetX_ + 3, legY, kCrabLeg);
        setPixelRotated(frame, offsetX_ + 4, legY, kCrabLeg);
        setPixelRotated(frame, offsetX_ + 6, legY, kCrabLeg);
    }

    // 5. Top strip for events and props (ly = 0..1)
    if (state_ == State::Thinking) {
        if (stateTimer_ > 0.55f) {
            static constexpr int kSpinX[4] = {3, 4, 4, 3};
            static constexpr int kSpinY[4] = {0, 0, 1, 1};
            int idx = step % 4;
            int tail = (idx + 3) % 4;
            setPixelRotated(frame, offsetX_ + kSpinX[idx], kSpinY[idx], kSparkGold);
            setPixelRotated(frame, offsetX_ + kSpinX[tail], kSpinY[tail], kSparkCoral);
        } else {
            setPixelRotated(frame, offsetX_ + 2, 1, kCodeGreen);
            setPixelRotated(frame, offsetX_ + 3, 1, kCodeGreen);
            setPixelRotated(frame, offsetX_ + 4, 0, kCodeGreen);
            setPixelRotated(frame, offsetX_ + 5, 0, kCodeGreen);
        }
    } else if (state_ == State::Coding) {
        int len1 = 2 + (step % 4);
        int len2 = 1 + ((step / 2) % 5);
        for (int i = 0; i < len1; ++i) {
            Color c = (i == 0) ? kCodePurple : ((i % 2 == 0) ? kSparkCyan : kCodeGreen);
            setPixelRotated(frame, 1 + i, 0, c);
        }
        for (int i = 0; i < len2; ++i) {
            Color c = (i == 0) ? kSparkGold : kSparkCyan;
            setPixelRotated(frame, 1 + i, 1, c);
        }
    } else if (state_ == State::GitPush) {
        int phase = step % 4;
        if (phase < 2) {
            int pkgY = 1 - phase;
            setPixelRotated(frame, 3, pkgY, kCodeGreen);
            setPixelRotated(frame, 4, pkgY, kSparkCyan);
        } else {
            for (int x = 2; x <= 5; ++x) {
                setPixelRotated(frame, x, 0, kCodeGreen);
            }
            setPixelRotated(frame, 3, 1, kSparkGold);
            setPixelRotated(frame, 4, 1, kSparkGold);
        }
    } else if (state_ == State::BugHunt) {
        if (stateTimer_ > 0.6f) {
            int bugX = (step % 6) + 1;
            int bugY = (step / 3) % 2;
            setPixelRotated(frame, bugX, bugY, kBugRed);
            if (bugX > 1) {
                setPixelRotated(frame, bugX - 1, bugY, kCodePurple);
            }
        } else {
            setPixelRotated(frame, 3, 0, kCodeGreen);
            setPixelRotated(frame, 4, 0, kCodeGreen);
            setPixelRotated(frame, 3, 1, kCodeGreen);
            setPixelRotated(frame, 4, 1, kCodeGreen);
        }
    } else if (state_ == State::Terminal) {
        setPixelRotated(frame, 1, 0, kCodeGreen);
        setPixelRotated(frame, 2, 1, kCodeGreen);
        if (stepAlt) {
            setPixelRotated(frame, 4, 1, kCursorWhite);
            setPixelRotated(frame, 5, 1, kCursorWhite);
        }
    } else if (state_ == State::Reading) {
        for (int x = 2; x <= 5; ++x) {
            setPixelRotated(frame, x, 0, kSparkCyan);
            setPixelRotated(frame, x, 1, kCursorWhite);
        }
        int cursor = 2 + ((step / 2) % 4);
        setPixelRotated(frame, cursor, 1, kSparkGold);
    } else if (state_ == State::Compacting) {
        int waveX = step % 8;
        for (int x = 1; x <= 6; ++x) {
            if (x < waveX) {
                if (x >= 3 && x <= 4) {
                    setPixelRotated(frame, x, 1, kCodeGreen);
                }
            } else if (x == waveX) {
                setPixelRotated(frame, x, 0, kSparkCyan);
                setPixelRotated(frame, x, 1, kSparkGold);
            } else {
                setPixelRotated(frame, x, (x % 2), kCodePurple);
            }
        }
    } else if (state_ == State::Music) {
        setPixelRotated(frame, offsetX_ + 0, baseY, kHeadphoneCyan);
        setPixelRotated(frame, offsetX_ + 7, baseY, kHeadphoneCyan);
        setPixelRotated(frame, stepAlt ? 2 : 5, 0, kSparkGold);
        setPixelRotated(frame, stepAlt ? 5 : 2, 1, kCodePurple);
    } else if (state_ == State::CoffeeBreak) {
        setPixelRotated(frame, 0, baseY - 1, kCoffeeBrown);
        setPixelRotated(frame, stepAlt ? 1 : 0, 1, kSteamWhite);
        setPixelRotated(frame, stepAlt ? 0 : 1, 0, kSteamWhite);
    } else if (state_ == State::Workout) {
        int barY = stepAlt ? baseY - 2 : baseY;
        setPixelRotated(frame, 0, barY, kSparkCyan);
        setPixelRotated(frame, 7, barY, kSparkCyan);
    } else if (state_ == State::Dance) {
        static constexpr Color kEqColors[4] = {kSparkCoral, kSparkGold, kCodeGreen, kSparkCyan};
        for (int i = 0; i < 4; ++i) {
            int x = 2 + i;
            bool high = ((step + i) % 2) == 0;
            setPixelRotated(frame, x, 1, kEqColors[i]);
            if (high) {
                setPixelRotated(frame, x, 0, kEqColors[(i + 1) % 4]);
            }
        }
    } else if (state_ == State::Eureka) {
        int exX = offsetX_ + 3;
        setPixelRotated(frame, exX, 0, kSparkGold);
        setPixelRotated(frame, exX, 1, kSparkCoral);
    } else if (state_ == State::Juggling) {
        static constexpr int kArcX[6] = {1, 2, 3, 4, 5, 6};
        static constexpr int kArcY[6] = {1, 0, 0, 0, 0, 1};
        int p1 = step % 6;
        int p2 = (step + 2) % 6;
        int p3 = (step + 4) % 6;
        setPixelRotated(frame, kArcX[p1], kArcY[p1], kSparkCoral);
        setPixelRotated(frame, kArcX[p2], kArcY[p2], kSparkGold);
        setPixelRotated(frame, kArcX[p3], kArcY[p3], kSparkCyan);
    } else if (state_ == State::PingPong) {
        int cycle = step % 10;
        int bx = (cycle <= 5) ? (1 + cycle) : (11 - cycle);
        int by = (bx == 3 || bx == 4) ? 0 : 1;
        setPixelRotated(frame, bx, by, kSparkGold);
    } else if (state_ == State::RainyDay) {
        for (int x = 1; x <= 5; ++x) {
            setPixelRotated(frame, x, 1, kSparkCoral);
        }
        setPixelRotated(frame, 3, 0, kSparkGold);
        setPixelRotated(frame, 0, stepAlt ? 0 : 1, kRainBlue);
        setPixelRotated(frame, 6, stepAlt ? 1 : 0, kRainBlue);
        setPixelRotated(frame, 7, stepAlt ? 0 : 1, kRainBlue);
    } else if (state_ == State::RocketLaunch) {
        int phase = step % 4;
        if (phase < 3) {
            int ry = 1 - (phase / 2);
            setPixelRotated(frame, 3, ry, kCursorWhite);
            setPixelRotated(frame, 4, ry, kCursorWhite);
            if (ry == 0) {
                setPixelRotated(frame, 3, 1, kSparkCoral);
                setPixelRotated(frame, 4, 1, kSparkGold);
            }
        } else {
            setPixelRotated(frame, 3, 1, kSteamWhite);
            setPixelRotated(frame, 4, 1, kSteamWhite);
        }
    } else if (state_ == State::MatrixRain) {
        static constexpr int kCols[4] = {0, 2, 5, 7};
        for (int i = 0; i < 4; ++i) {
            int dropY = (step + i * 2) % 3;
            if (dropY < 2) {
                setPixelRotated(frame, kCols[i], dropY, kCodeGreen);
                if (dropY == 1) {
                    setPixelRotated(frame, kCols[i], 0, kCodeDimGreen);
                }
            }
        }
    } else if (state_ == State::Scanning) {
        int scanX = 1 + (step % 6);
        setPixelRotated(frame, scanX, 0, kSparkCyan);
        setPixelRotated(frame, scanX, 1, kSparkCyan);
        if (scanX == 2 || scanX == 5) {
            setPixelRotated(frame, scanX, 1, kSparkGold);
        }
    } else if (state_ == State::LaserFocus) {
        int buildW = 1 + (step % 4);
        for (int i = 0; i < buildW; ++i) {
            setPixelRotated(frame, 2 + i, 0, kSparkGold);
        }
        setPixelRotated(frame, stepAlt ? 2 : 5, 1, kSparkCyan);
    } else if (state_ == State::MagicTrick) {
        if (stepAlt) {
            setPixelRotated(frame, 3, 1, kCodePurple);
            setPixelRotated(frame, 4, 1, kCodePurple);
        } else {
            setPixelRotated(frame, 2, 0, kSparkGold);
            setPixelRotated(frame, 5, 0, kSparkCyan);
            setPixelRotated(frame, 3, 1, kHeartPink);
            setPixelRotated(frame, 4, 1, kCodeGreen);
        }
    } else if (state_ == State::HeartLove) {
        // Heartbeat: two quick beats (big heart), then a pause (small heart).
        bool beat = (step % 4) == 0 || (step % 4) == 2;
        if (beat) {
            // Big 6x3 heart above the head
            static constexpr int kBig[][2] = {
                {1, 0}, {2, 0}, {5, 0}, {6, 0},
                {1, 1}, {2, 1}, {3, 1}, {4, 1}, {5, 1}, {6, 1},
                {2, 2}, {3, 2}, {4, 2}, {5, 2},
            };
            for (const auto &p : kBig) setPixelRotated(frame, p[0], p[1], kHeartPink);
        } else {
            // Small 4x3 heart
            static constexpr int kSmall[][2] = {
                {2, 0}, {5, 0},
                {2, 1}, {3, 1}, {4, 1}, {5, 1},
                {3, 2}, {4, 2},
            };
            for (const auto &p : kSmall) setPixelRotated(frame, p[0], p[1], kHeartPink);
        }
    } else if (state_ == State::FireBreath) {
        setPixelRotated(frame, 3, 1, kSparkCoral);
        setPixelRotated(frame, 4, 1, kSparkCoral);
        setPixelRotated(frame, stepAlt ? 2 : 3, 0, kSparkGold);
        setPixelRotated(frame, stepAlt ? 4 : 5, 0, kSparkGold);
    } else if (state_ == State::Celebrate) {
        // Fireworks: a rocket goes up, bursts into a ring and showers sparks.
        // Each salvo comes from the other side and in another color.
        static constexpr Color kBurst[4] = {kSparkGold, kSparkCyan, kHeartPink, kCodeGreen};
        int shot = step / 6;
        int t = step % 6;
        bool mirror = (shot % 2) == 1;
        const Color &bc = kBurst[shot % 4];
        auto spark = [&](int x, int y, const Color &c) {
            setPixelRotated(frame, mirror ? (FACE_WIDTH - 1 - x) : x, y, c);
        };
        if (t == 0) {
            spark(2, 1, kSparkCoral);                    // rocket launch
        } else if (t == 1) {
            spark(2, 0, kCursorWhite);                   // rocket at the top
            spark(2, 1, kSparkCoral);                    // trail
        } else if (t == 2) {
            spark(2, 0, kCursorWhite);                   // flash
            spark(1, 0, bc); spark(3, 0, bc); spark(2, 1, bc);
        } else if (t == 3) {
            spark(1, 1, bc); spark(3, 1, bc);            // ring expanding
            spark(0, 0, bc); spark(4, 0, bc);
        } else if (t == 4) {
            spark(1, 1, kSparkGold); spark(4, 1, bc);    // sparks falling
        }
    } else if (state_ == State::Sleeping) {
        int zPhase = step % 3;
        if (zPhase == 0) {
            setPixelRotated(frame, 5, 1, kSleepBlue);
        } else if (zPhase == 1) {
            setPixelRotated(frame, 6, 0, kSleepBlue);
        } else {
            setPixelRotated(frame, 5, 1, kSleepBlue);
            setPixelRotated(frame, 6, 0, kSleepBlue);
        }
    }

    return frame;
}