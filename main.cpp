/*****************************************************************************
* | File      	:   main.cpp
* | Author      :   poconoco, https://www.youtube.com/@nocomake
* | Assisted by :   Claude AI code generation
* | Modified by :   Warden_XD, https://github.com/Dan4ik27022008
* | License     :   MIT
* | Function    :   Main execution routines for pendant with IMU, 8x8 RGB LED
*                   matrix and switchable faces.
******************************************************************************/

extern "C" {
    #include "DEV_Config.h"
    #include "WS2812.h"
    #include "QMI8658.h"
}

#include "pico/stdlib.h"
#include "pico/time.h"
#include "pico/low_power.h"
#include "pico/aon_timer.h"
#include "hardware/clocks.h"
#include "hardware/pll.h"
#include "hardware/powman.h"
#include "hardware/vreg.h"

#include "Face.h"
#include "FaceSwitcher.h"
#include "CrabFace.h"
#include "FluidFace.h"
#include "MinecraftFace.h"
#include "FlappyFace.h"
#include "SnakeFace.h"
#include "HeartFace.h"
#include "CatFace.h"
#include "LifeFace.h"
#include "HourglassFace.h"
#include "LavaLampFace.h"
#include "FortuneBallFace.h"
#include "DiceFace.h"
#include "CoinFace.h"
#include "MoodRingFace.h"
#include "FireFace.h"
#include "AuroraFace.h"
#include "KaleidoscopeFace.h"
#include "AquariumFace.h"
#include "YinYangFace.h"
#include "SkullFace.h"
#include "SnowfallFace.h"
#include "ChristmasTreeFace.h"
#include "WinterArtFace.h"
#include "FireworksFace.h"

#include <array>
#include <cmath>

/*
- RGB LED matrix coordinates description
- =======================================
- The program is set so that when the USB port is facing upward,
- the upper left corner of the matrix is (0,0) and the lower right corner is (7,7)
 *
- Faces
- =====
- Each visualization is a Face (see faces/base/Face.h); FaceSwitcher shows
- one at a time out of the kFaceFactories list below, advancing to the next
- on a double-tap of the board's face. The list holds factories rather than
- Faces, so only the Face currently on screen exists (see FaceFactory in
- faces/base/Face.h).
 */

// Frame pacing. Each frame reads the IMU, advances the active Face, dithers
// and starts the LED DMA; the CPU then sleeps (WFE) until the next frame is
// due instead of spinning. 400 Hz keeps what the old free-running loop gave
// in practice (~250-450 frames/s depending on the Face): small enough
// physics steps for FluidFace to keep its look (it visibly loses volume
// while sloshing above ~6 ms per step), a sampling rate fast enough for
// DoubleTapDetector's single-sample spikes, and a dither rate high enough
// that dim pixels don't flicker. If a frame's work takes longer than this
// (FluidFace at a low clock), the loop simply runs back to back.
// The LED frame itself takes 2.22 ms (64 px * 30 us + latch), so this is
// also about the shortest period the matrix can be refreshed at.
static constexpr uint64_t kFramePeriodUs = 2500;

// Core voltage. The SDK leaves it at the 1.10 V needed for 150 MHz; the
// 96 MHz clock set in CMakeLists.txt is comfortably within what 1.00 V
// supports, and dynamic power scales with V^2 (~17% less). If the pendant
// ever crashes or glitches, go back to VREG_VOLTAGE_1_10 first.
static constexpr vreg_voltage kCoreVoltage = VREG_VOLTAGE_1_00;

// Prints frames/s and how much of the time the CPU was busy to USB serial
// every few seconds (needs PENDANT_USB_STDIO). Useful when tuning the clock.
static constexpr bool kPrintLoopStats = false;

// The time delta handed to Faces each frame is clamped to this range so a
// slow frame (e.g. while debugging) can't destabilize a solver or make
// FaceSwitcher's double-tap detection see an unreasonable jump, and so the
// first frame's delta isn't zero.
#define MIN_DT_S 0.0005f
#define MAX_DT_S 0.05f

// Overall display brightness, independent of whichever Face is active:
// 0.0 = off, 1.0 = the Face's own full-intensity output (see Color's
// scale in Face.h). Applied via per-pixel-per-channel dithering rather than
// directly scaling values down or blanking whole frames -- scaling shrinks
// the already-small 0..LED_BRIGHTNESS integer range further, leaving too
// few distinct levels for a smooth gradient or correct color-weight ratios;
// blanking whole frames dims correctly but flickers, since the entire
// display swings between lit and dark in lockstep. Dithering each channel
// independently spreads that same on/off averaging across many independent
// accumulators instead of one global one, so it settles on the right
// average brightness and hue without the whole matrix visibly strobing.
static constexpr float kBrightness = 0.3f;

// Налаштування автовимкнення за часом (вимкнення LED і WFI-сон після заданого часу)
static constexpr bool  kEnableAutoPowerOff      = true;    // true — увімкнути автовимкнення, false — вимкнути
static constexpr float kAutoPowerOffMinutes     = 60.0f;  // час до вимкнення у хвилинах (60.0f = 1 годинa)
static constexpr bool  kAutoPowerOffResetOnMove = true;    // false — загальний час роботи; true — скидати таймер при русі

// Налаштування енергозбереження (вимкнення LED і WFI-сон при перевертанні вниз)
static constexpr float kFaceDownZSign         = 1.0f;      // знак осі Z світлодіодами вниз (-1.0f або +1.0f)
static constexpr float kFaceDownZThreshold    = 0.85f;     // наскільки рівно лежить матрицею вниз
static constexpr float kFaceDownSleepDelaySec = 4.0f;      // затримка без рухів до вимкнення (секунд)
static constexpr uint32_t kDeepSleepPollMs    = 80;        // інтервал опитування датчика під час перевірки тряски (мс)

// Глибокий сон: CPU повністю зупиняється (dormant) і прокидається від
// датчика руху (Wake-on-Motion на лінії INT1 -> GPIO8). Після руху протягом
// kShakeCheckWindowMs опитується акселерометр, як і раніше, і якщо тряски
// не було — знову засинає. false — старий режим: опитування кожні kDeepSleepPollMs.
static constexpr bool     kUseWakeOnMotion        = true;
static constexpr uint8_t  kWakeOnMotionThresholdMg = 200;  // поріг руху для пробудження CPU (мг, 1..255)
static constexpr uint32_t kShakeCheckWindowMs     = 1500;  // скільки чекати на тряску після руху (мс)
static constexpr uint32_t kDormantCheckMs         = 500;   // резервне пробудження для перевірки датчика (мс)
static constexpr float    kDormantMoveMg          = 300.0f; // резерв: така зміна прискорення між перевірками = рух (мг)

// Вбудовані фільтри нижніх частот датчика руху: -1 — вимкнено, 0..3 — режим
// (3 — найслабше згладжування, 0 — найсильніше).
// Акселерометр — вимкнено. Виміряно на цьому брелоку в спокої: шум і без
// фільтра лише 3-5 мг (~0.3° нахилу, на екрані 8x8 непомітно), а жоден режим
// фільтра його помітно не зменшив. Натомість фільтр згладжує саме ті різкі
// сплески тривалістю 1-2 мс, якими є постукування, а розпізнавання налаштоване
// на нефільтрованих даних. Гіроскоп використовують лише краб і Flappy як
// ознаку руху — йому легкий фільтр не шкодить.
static constexpr int   kAccelLowPassMode      = -1;
static constexpr int   kGyroLowPassMode       = 3;

// Подвійне постукування: рахувати лише постукування по екрану, а удари по
// задній кришці (брелок б'ється об груди під час ходьби) ігнорувати.
// Напрямок визначається з kFaceDownZSign. Пороги налаштовані за записами з
// tools/imu-recorder (див. faces/base/DoubleTapDetector.h).
static constexpr bool  kFrontTapsOnly         = true;
// Друкувати в USB-консоль кожен удар: силу зі знаком і чи зарахований він
// ("knock +2650 mg, motion before 8: counted"). Для перевірки налаштувань.
static constexpr bool  kPrintTaps             = false;

// Чутливість пробудження через сильну тряску
static constexpr float kWakeShakeThreshold    = 9.0f;      // поріг сили поштовху (менше = легше розбудити)
static constexpr int   kWakeRequiredShakes    = 2;         // скільки різких поштовхів потрібно
static constexpr uint64_t kWakeShakeWindowUs  = 500000;    // вікно часу для серії поштовхів (0.5 с)

// Per-pixel-per-channel dither accumulators for kBrightness; persists
// across frames regardless of which Face is currently active.
static std::array<std::array<std::array<float, 3>, FACE_HEIGHT>, FACE_WIDTH> ditherAcc;

// ---------------------------------------------------------------------------
// IMU recording over USB, for tuning tap detection on real data. Off until
// the PC sends 'R' over the USB serial port (tools/imu-recorder does this);
// 'S' stops it. While on, every 1 kHz sample, every knock the double-tap
// detector sees and every face switch are streamed as text lines:
//   S,<t_us>,<ax>,<ay>,<az>      accelerometer sample, mg
//   K,<t_us>,<mg>,<counted 0/1>,<verdict>,<motion before>
//                                knock: peak jump signed by side, whether it
//                                counted, why (DoubleTapDetector::Verdict) and
//                                the background motion just before it
//   W,<t_us>,<face index>        double-tap switched the face
// and face-down sleep is held off so the pendant can lie on a table.
// ---------------------------------------------------------------------------
#if LIB_PICO_STDIO_USB
static bool gRecording = false;
static char gRecBuf[2048];
static int gRecLen = 0;

static void recFlush() {
    if (gRecLen > 0) {
        stdio_put_string(gRecBuf, gRecLen, false, false);
        gRecLen = 0;
    }
}

template <typename... Args>
static void recLine(const char *fmt, Args... args) {
    if (gRecLen > (int)sizeof(gRecBuf) - 64) recFlush();
    int n = snprintf(gRecBuf + gRecLen, sizeof(gRecBuf) - gRecLen, fmt, args...);
    if (n > 0) gRecLen += n;
}
#else
static constexpr bool gRecording = false;
template <typename... Args>
static void recLine(const char *, Args...) {}
static void recFlush() {}
#endif

static inline float clampf(float x, float lo, float hi) {
    if (x < lo) return lo;
    if (x > hi) return hi;
    return x;
}

// Stops clocks nothing here uses. runtime_init_clocks() turns them all back
// on (also when it restores the clocks after dormant sleep), so this is
// called again after every wake.
static void stopUnusedClocks() {
    clock_stop(clk_adc);
#if HAS_HSTX
    clock_stop(clk_hstx);
#endif
#if !LIB_PICO_STDIO_USB
    // With the system clock on PLL_SYS and clk_peri derived from it, the USB
    // PLL only feeds USB and the ADC, so it can go too.
    clock_stop(clk_usb);
    pll_deinit(pll_usb);
#endif
}

// Shake-to-wake detection, unchanged from the original sleep loop: samples
// the accelerometer every kDeepSleepPollMs and counts sudden jumps. The
// accelerometer runs in the same 8g / 1 kHz mode as when awake (gyro off),
// so kWakeShakeThreshold behaves exactly as tuned. Between samples the CPU
// sleeps with its clocks gated. Returns true once the wake gesture is seen,
// false if windowMs (0 = forever) passes without a single strong shake.
static bool watchForShakeGesture(float prevAcc[3], float baselineMag, uint32_t windowMs) {
    int shakeHits = 0;
    uint64_t firstShakeUs = 0;
    uint64_t deadlineUs = time_us_64() + (uint64_t)windowMs * 1000;

    while (windowMs == 0 || time_us_64() < deadlineUs) {
        if (low_power_sleep_for_ms(kDeepSleepPollMs, nullptr, false) != 0) {
            sleep_ms(kDeepSleepPollMs);
        }

        float acc[3];
        QMI8658_read_acc_mg(acc);

        float accelMag = sqrtf(acc[0] * acc[0] + acc[1] * acc[1] + acc[2] * acc[2]);
        float magDelta = fabsf(accelMag - baselineMag) / baselineMag;
        float dx = (acc[0] - prevAcc[0]) / baselineMag;
        float dy = (acc[1] - prevAcc[1]) / baselineMag;
        float dz = (acc[2] - prevAcc[2]) / baselineMag;
        float vecJerk = sqrtf(dx * dx + dy * dy + dz * dz);

        float shakeStrength = (magDelta > vecJerk * 0.7f) ? magDelta : (vecJerk * 0.7f);
        uint64_t nowUs = time_us_64();

        if (shakeStrength > kWakeShakeThreshold) {
            if (shakeHits == 0 || (nowUs - firstShakeUs) > kWakeShakeWindowUs) {
                shakeHits = 1;
                firstShakeUs = nowUs;
            } else {
                shakeHits++;
            }
            if (shakeHits >= kWakeRequiredShakes) {
                return true;
            }
            // Still shaking: keep listening.
            deadlineUs = nowUs + (uint64_t)windowMs * 1000;
        } else if (shakeHits > 0 && (nowUs - firstShakeUs) > kWakeShakeWindowUs) {
            shakeHits = 0;
        }

        prevAcc[0] = acc[0];
        prevAcc[1] = acc[1];
        prevAcc[2] = acc[2];
    }
    return false;
}

// Puts the whole chip into dormant mode (all oscillators stopped, ~uA-mA
// instead of ~10 mA) until the IMU reports motion. The IMU's Wake-on-Motion
// toggles INT1 (GPIO8), which wakes the chip at once; as a fallback, in case
// that line isn't wired or the sensor variant doesn't drive it, the chip
// also wakes every kDormantCheckMs, checks the WoM status bit and whether
// the acceleration changed, and goes straight back to dormant if not.
static void waitForMotionDormant() {
    float ref[3];
    QMI8658_read_acc_mg(ref);

    for (;;) {
        // WoM *toggles* INT1 on each event, so wait for the opposite of the
        // current level. If it toggles in between, this wakes immediately.
        bool level = gpio_get(DOF_INT1);
        uint32_t wakeEvent = level ? GPIO_IRQ_LEVEL_LOW : GPIO_IRQ_LEVEL_HIGH;
        gpio_set_dormant_irq_enabled(DOF_INT1, wakeEvent, true);

        if (low_power_dormant_for_ms(kDormantCheckMs, DORMANT_CLOCK_SOURCE_LPOSC, nullptr) != 0) {
            // Couldn't go dormant: still wait, just less deeply.
            gpio_set_dormant_irq_enabled(DOF_INT1, wakeEvent, false);
            sleep_ms(kDormantCheckMs);
        }

        // Whichever source woke us, disarm both: the timer alarm is left armed
        // when the GPIO wins.
        gpio_set_dormant_irq_enabled(DOF_INT1, wakeEvent, false);
        aon_timer_disable_alarm();
        powman_disable_alarm_wakeup();
        stopUnusedClocks();

        bool motion = gpio_get(DOF_INT1) != level;
        motion = QMI8658_wake_on_motion_event() || motion;

        float acc[3];
        QMI8658_read_acc_mg(acc);
        float dx = acc[0] - ref[0], dy = acc[1] - ref[1], dz = acc[2] - ref[2];
        if (sqrtf(dx * dx + dy * dy + dz * dz) > kDormantMoveMg) {
            motion = true;
        }
        ref[0] = acc[0];
        ref[1] = acc[1];
        ref[2] = acc[2];

        if (motion) {
            return;
        }
    }
}

// The whole power-save state: LEDs off, gyro off, CPU dormant until moved,
// then awake just long enough to look for the shake gesture. Returns when
// the pendant should wake up. lastAcc is the last awake reading (mg).
static void powerSaveSleep(float baselineMag, const float lastAcc[3]) {
    WS2812_clear();
    WS2812_show();
    WS2812_wait_idle(); // the frame must be fully out before clocks stop

    float prevAcc[3] = {lastAcc[0], lastAcc[1], lastAcc[2]};

    if constexpr (!kUseWakeOnMotion) {
        QMI8658_set_active_mode(false);
        watchForShakeGesture(prevAcc, baselineMag, 0);
        return;
    }

    for (;;) {
        QMI8658_enter_wake_on_motion(kWakeOnMotionThresholdMg, 2);
        waitForMotionDormant();
        QMI8658_exit_wake_on_motion();

        QMI8658_set_active_mode(false);
        sleep_ms(5); // let the accelerometer produce its first samples
        QMI8658_read_acc_mg(prevAcc);

        if (watchForShakeGesture(prevAcc, baselineMag, kShakeCheckWindowMs)) {
            return;
        }
    }
}

// Every Face in the double-tap cycle, in the order it's cycled through; the
// first entry is what shows at startup. Each line creates a Face rather than
// being one -- FaceSwitcher calls a factory only while its Face is on screen
// and deletes the Face again on the way out -- so a line can be commented
// out, reordered, or added here freely, and an entry that's never reached
// costs no RAM and no startup time.
static constexpr FaceFactory kFaceFactories[] = {
    [] () -> Face * { return new CrabFace{}; },

    [] () -> Face * { return new FluidFace{Color{0.0f, 1.0f, 0.0f}}; },  // green
    // [] () -> Face * { return new FluidFace{Color{0.6f, 0.2f, 0.0f}}; },  // yellow
    // [] () -> Face * { return new FluidFace{Color{0.0f, 0.4f, 0.4f}}; },  // cyan
    // [] () -> Face * { return new FluidFace{Color{1.0f, 0.0f, 0.0f}}; },  // red
    // [] () -> Face * { return new FluidFace{Color{0.4f, 0.0f, 0.4f}}; },  // magenta
    // [] () -> Face * { return new FluidFace{Color{0.3f, 0.3f, 0.2f}}; },  // white

    [] () -> Face * { return new LifeFace{}; },
    // [] () -> Face * { return new CatFace{}; },

    // [] () -> Face * { return new MinecraftFace{}; },
    // [] () -> Face * { return new FlappyFace{}; },
    [] () -> Face * { return new SnakeFace{}; },
    [] () -> Face * { return new HeartFace{}; },

    // Сенсорні ефекти (IMU + датчик температури)
    [] () -> Face * { return new HourglassFace{}; },     // пісочний годинник
    [] () -> Face * { return new LavaLampFace{}; },      // лава-лампа
    [] () -> Face * { return new FortuneBallFace{}; },   // куля передбачень: потрусити й покласти
    [] () -> Face * { return new DiceFace{}; },          // кубик D6: потрусити й покласти
    [] () -> Face * { return new CoinFace{}; },          // монетка: потрусити й покласти
    [] () -> Face * { return new MoodRingFace{}; },      // кільце настрою (температура; струснути — градуси)

    // Процедурні анімації
    [] () -> Face * { return new FireFace{}; },          // камін (нахил — вітер)
    [] () -> Face * { return new AuroraFace{}; },        // північне сяйво
    [] () -> Face * { return new KaleidoscopeFace{}; },  // калейдоскоп (струснути — новий візерунок)

    // Анімації та піксель-арт
    [] () -> Face * { return new AquariumFace{}; },      // акваріум
    [] () -> Face * { return new YinYangFace{}; },       // інь-янь
    [] () -> Face * { return new SkullFace{}; },         // череп

    // Зимові
    [] () -> Face * { return new SnowfallFace{}; },      // снігопад (струснути — сніжна куля)
    [] () -> Face * { return new ChristmasTreeFace{}; }, // ялинка
    [] () -> Face * { return new WinterArtFace{}; },     // сніговик, сніжинка, подарунок
    [] () -> Face * { return new FireworksFace{}; },     // новорічний салют
};

int main()
{
    vreg_set_voltage(kCoreVoltage);
    stopUnusedClocks();

    if (DEV_Module_Init() != 0) {
        return -1;
    }
#if LIB_PICO_STDIO_USB
    // Give the host a moment to enumerate USB so the init messages show up.
    sleep_ms(1000);
#endif

    QMI8658_init();
    QMI8658_set_lowpass(kAccelLowPassMode, kGyroLowPassMode);
    WS2812_init();

    // INT1 from the IMU, used only to wake from dormant sleep. Bus keeper
    // instead of a pull: no static current whichever level the line rests
    // at, and it doesn't float if the line turns out not to be connected.
    gpio_init(DOF_INT1);
    gpio_set_dir(DOF_INT1, GPIO_IN);
    gpio_set_pulls(DOF_INT1, true, true);

    // Constructing this also creates the first Face in kFaceFactories, and
    // nothing else; the rest are created only as they're switched to.
    static FaceSwitcher switcher(kFaceFactories);

    // QMI8658_init() starts with accel + gyro on; drop the gyro unless the
    // Face on screen reads it.
    bool gyroOn = switcher.usesGyro();
    QMI8658_set_active_mode(gyroOn);

    // With the LEDs facing down Z reads +1 g (for kFaceDownZSign = +1), so
    // +Z points out of the back: a tap on the screen shoves the board along
    // +Z and its first spike is positive.
    switcher.setTapSign(kFrontTapsOnly ? (kFaceDownZSign > 0.0f ? 1 : -1) : 0);

    // Latest IMU reading, kept between frames. Seeded with one direct read,
    // then fed by the 1 kHz background stream (see QMI8658_stream_* and
    // DoubleTapDetector for why every sample matters).
    float acc[3], gyro[3];
    QMI8658_read_xyz(acc, gyro, nullptr);
    if (!gyroOn) gyro[0] = gyro[1] = gyro[2] = 0.0f;
    QMI8658_stream_start(gyroOn);

    uint64_t lastUs = time_us_64();
    uint64_t lastStreamUs = lastUs;
    uint64_t lastTapSampleUs = 0;
    uint64_t nextFrameUs = lastUs;
    uint64_t awakeStartUs = lastUs;
    constexpr uint64_t kAutoPowerOffUs = static_cast<uint64_t>(kAutoPowerOffMinutes * 60.0f * 1000000.0f);

    // Контроль нерухомості при перевертанні вниз
    float faceDownStillSec = 0.0f;
    bool hasPrevOrient = false;
    float prevOrient[3] = {0.0f, 0.0f, 0.0f};

    // kPrintLoopStats
    uint64_t statsStartUs = lastUs;
    uint64_t statsBusyUs = 0;
    uint32_t statsFrames = 0;

    while (1)
    {
        sleep_until(from_us_since_boot(nextFrameUs));

        uint64_t nowUs = time_us_64();
        nextFrameUs += kFramePeriodUs;
        if (nextFrameUs < nowUs) {
            nextFrameUs = nowUs; // running late: don't try to catch up in a burst
        }

        float dtSeconds = clampf((float)(nowUs - lastUs) / 1000000.0f, MIN_DT_S, MAX_DT_S);
        uint32_t dtUs = (uint32_t)(dtSeconds * 1000000.0f);
        lastUs = nowUs;

        // Everything the sensor measured since the last frame: every sample
        // goes to the double-tap detector, the newest one to the Face.
#if LIB_PICO_STDIO_USB
        // Recording on/off commands from the PC; "L<0-3|x>" switches the
        // accelerometer's low-pass filter (for testing it; not saved).
        static bool lpfCommand = false;
        for (int c; (c = getchar_timeout_us(0)) >= 0;) {
            if (lpfCommand) {
                lpfCommand = false;
                int mode = (c >= '0' && c <= '3') ? c - '0' : -1;
                QMI8658_stream_stop();
                QMI8658_set_lowpass(mode, kGyroLowPassMode);
                unsigned ctrl5 = QMI8658_read_ctrl5();
                QMI8658_stream_start(gyroOn);
                switcher.resetTaps();
                recLine("# LPF accel=%d ctrl5=0x%02x\n", mode, ctrl5);
                recFlush();
            } else if (c == 'L') {
                lpfCommand = true;
            } else if (c == 'R' && !gRecording) {
                gRecording = true;
                recLine("# REC start face=%u front_only=%d\n", (unsigned)switcher.activeIndex(), (int)kFrontTapsOnly);
            } else if (c == 'S' && gRecording) {
                recLine("# REC stop errors=%u\n", QMI8658_stream_errors());
                recFlush();
                gRecording = false;
            }
        }
#endif

        QMI8658_StreamSample streamed;
        // Sample times are the low 32 bits of the microsecond clock; widen
        // them against a fresh reading of the full clock. The difference is
        // signed on purpose: the stream's timer interrupt can add a sample
        // *while* this loop runs, i.e. one newer than now64. Treating that
        // as unsigned made it look ~71 minutes old, and such a jump back in
        // time made the double-tap detector drop the first tap of a pair --
        // the reason double-taps so often didn't register at all.
        uint64_t now64 = time_us_64();
        uint32_t now32 = (uint32_t)now64;
        while (QMI8658_stream_pop(&streamed)) {
            QMI8658_stream_convert(&streamed, acc, gyro);
            if (gRecording) {
                recLine("S,%u,%d,%d,%d\n", streamed.t_us, (int)acc[0], (int)acc[1], (int)acc[2]);
            }
            uint64_t sampleUs = now64 - (int64_t)(int32_t)(now32 - streamed.t_us);
            if (sampleUs > lastTapSampleUs) {
                switcher.feedTapSample(acc, sampleUs);
                lastTapSampleUs = sampleUs;
            }
            lastStreamUs = nowUs;
        }
        // Safety net: if the stream has stalled (bus errors, or it couldn't
        // start), read directly so the Faces never freeze, and restart it.
        if (nowUs - lastStreamUs > 50000) {
            QMI8658_stream_stop();
            QMI8658_read_xyz(acc, gyro, nullptr);
            if (!gyroOn) gyro[0] = gyro[1] = gyro[2] = 0.0f;
            switcher.resetTaps(); // a gap in the samples; don't read a jump across it as a tap
            QMI8658_stream_start(gyroOn);
            lastStreamUs = nowUs;
        }

        ImuSample sample;
        sample.accel[0] = acc[0];
        sample.accel[1] = acc[1];
        sample.accel[2] = acc[2];
        sample.gyro[0] = gyro[0];
        sample.gyro[1] = gyro[1];
        sample.gyro[2] = gyro[2];

        float accelMag = sqrtf(acc[0] * acc[0] + acc[1] * acc[1] + acc[2] * acc[2]);
        if (accelMag > 0.0f) {
            sample.orientation[0] = acc[0] / accelMag;
            sample.orientation[1] = acc[1] / accelMag;
            sample.orientation[2] = acc[2] / accelMag;
        } else {
            sample.orientation[0] = sample.orientation[1] = sample.orientation[2] = 0.0f;
        }

        // Перевірка положення "світлодіодами вниз" без рухів
        float orientJerk = 0.0f;
        if (hasPrevOrient) {
            float dx = sample.orientation[0] - prevOrient[0];
            float dy = sample.orientation[1] - prevOrient[1];
            float dz = sample.orientation[2] - prevOrient[2];
            orientJerk = sqrtf(dx * dx + dy * dy + dz * dz);
        }
        prevOrient[0] = sample.orientation[0];
        prevOrient[1] = sample.orientation[1];
        prevOrient[2] = sample.orientation[2];
        hasPrevOrient = true;

        if constexpr (kAutoPowerOffResetOnMove) {
            if (orientJerk > 0.08f) {
                awakeStartUs = nowUs;
            }
        }

        bool autoOffExpired = kEnableAutoPowerOff && ((nowUs - awakeStartUs) >= kAutoPowerOffUs);
        bool isFaceDown = (sample.orientation[2] * kFaceDownZSign) > kFaceDownZThreshold;

        if (isFaceDown && orientJerk < 0.05f) {
            faceDownStillSec += dtSeconds;
        } else {
            faceDownStillSec = 0.0f;
        }

        if (!gRecording && (autoOffExpired || faceDownStillSec >= kFaceDownSleepDelaySec)) {
            for (int x = 0; x < FACE_WIDTH; x++) {
                for (int y = 0; y < FACE_HEIGHT; y++) {
                    ditherAcc[x][y][0] = ditherAcc[x][y][1] = ditherAcc[x][y][2] = 0.0f;
                }
            }

            QMI8658_stream_stop(); // the sleep code talks to the sensor itself
            powerSaveSleep((accelMag > 0.0f) ? accelMag : 1.0f, acc);

            // Awake again.
            gyroOn = switcher.usesGyro();
            QMI8658_set_active_mode(gyroOn);
            QMI8658_stream_start(gyroOn);
            switcher.resetTaps();
            faceDownStillSec = 0.0f;
            hasPrevOrient = false;
            nowUs = time_us_64();
            lastStreamUs = nowUs;
            awakeStartUs = nowUs;
            lastUs = nowUs;
            nextFrameUs = nowUs;
            statsStartUs = nowUs;
            statsBusyUs = 0;
            statsFrames = 0;
            continue;
        }

        switcher.feedImu(sample);
        std::size_t faceBefore = switcher.activeIndex();
        FaceFrame frame = switcher.getFrame(dtUs);

        {
            static const char *const kVerdictText[] = {"counted", "ignored: other side", "ignored: was moving", "ignored: too weak"};
            float knockMg, motionBefore;
            int verdict;
            if ((kPrintTaps || gRecording) && switcher.takeKnock(knockMg, verdict, motionBefore)) {
                if (gRecording) {
                    recLine("K,%u,%d,%d,%d,%d\n", (unsigned)nowUs, (int)knockMg, (int)(verdict == 0), verdict, (int)motionBefore);
                } else {
                    printf("knock %+.0f mg, motion before %.0f: %s\n", knockMg, motionBefore, kVerdictText[verdict & 3]);
                }
            }
            if (gRecording && switcher.activeIndex() != faceBefore) {
                recLine("W,%u,%u\n", (unsigned)nowUs, (unsigned)switcher.activeIndex());
            }
            recFlush();
        }

        // A double-tap may have switched to a Face with different needs.
        if (switcher.usesGyro() != gyroOn) {
            gyroOn = switcher.usesGyro();
            QMI8658_stream_stop();
            QMI8658_set_gyro_enabled(gyroOn);
            QMI8658_stream_start(gyroOn);
            if (!gyroOn) gyro[0] = gyro[1] = gyro[2] = 0.0f;
        }

        WS2812_clear();
        for (int x = 0; x < FACE_WIDTH; x++)
        {
            for (int y = 0; y < FACE_HEIGHT; y++)
            {
                const Color &p = frame.pixels[x][y];
                // Clamped (and NaN-safe: comparisons with NaN are false, so
                // NaN becomes 0): a bad value from any Face would otherwise
                // stick in that LED's accumulator for good, even after
                // switching to another Face, and casting a negative or NaN
                // level to uint8_t below is undefined.
                float targets[3];
                const float channels[3] = {p.r, p.g, p.b};
                for (int c = 0; c < 3; c++) {
                    float v = channels[c] * kBrightness;
                    targets[c] = (v > 0.0f) ? (v < 255.0f ? v : 255.0f) : 0.0f;
                }

                // Each channel's true (fractional, brightness-scaled) target
                // is accumulated over time and only the integer part is
                // ever sent to the LED; the fractional remainder carries
                // into the next frame. So e.g. a target of 0.4 shows as 1
                // on ~40% of frames and 0 the rest, averaging out to the
                // right brightness and hue without ever needing to round a
                // small value down to a flat, wrong zero.
                uint8_t out[3];
                for (int c = 0; c < 3; c++) {
                    ditherAcc[x][y][c] += targets[c];
                    float level = floorf(ditherAcc[x][y][c]);
                    ditherAcc[x][y][c] -= level;
                    out[c] = (uint8_t)level;
                }
                WS2812_set_pixel(x, y, out[0], out[1], out[2]);
            }
        }
        WS2812_show();

        if constexpr (kPrintLoopStats) {
            uint64_t endUs = time_us_64();
            statsBusyUs += endUs - nowUs;
            statsFrames++;
            if (endUs - statsStartUs >= 5000000) {
                float spanS = (endUs - statsStartUs) / 1000000.0f;
                printf("loop: %.0f frames/s, CPU busy %.0f%%, gyro %s, IMU read errors %u\n",
                       statsFrames / spanS, 100.0f * statsBusyUs / (endUs - statsStartUs),
                       gyroOn ? "on" : "off", QMI8658_stream_errors());
                statsStartUs = endUs;
                statsBusyUs = 0;
                statsFrames = 0;
            }
        }
    }

    DEV_Module_Exit();
}
