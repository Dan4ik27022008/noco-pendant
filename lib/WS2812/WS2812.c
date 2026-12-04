#include "WS2812.h"
#include "WS2812.pio.h"

#include "hardware/dma.h"

LEDController led_ctrl;
PIO pio = pio0;
int sm = 0;

// The frame is streamed to the PIO by DMA, so the CPU doesn't spin for the
// ~1.9 ms it takes to clock 64 pixels out at 800 kHz (it used to busy-wait
// in pio_sm_put_blocking() for most of that, every frame) and can sleep
// instead. dma_buf holds the GRB words of the frame currently being sent;
// it's separate from led_ctrl.leds so the next frame can be drawn while the
// previous one is still going out.
static int dma_chan = -1;
static uint32_t dma_buf[NUM_LEDS];

// Earliest time the next frame may start: the end of the current frame's
// bits plus the WS2812 reset/latch gap (>= 280 us on newer parts; there's no
// "done" signal for the last bits leaving the PIO's FIFO, so this is timed).
static absolute_time_t next_frame_allowed;

#define WS2812_BIT_US_X1000 1250u                                   // 1.25 us per bit at 800 kHz
#define WS2812_FRAME_US ((NUM_LEDS * 24u * WS2812_BIT_US_X1000) / 1000u) // 1920 us
#define WS2812_RESET_US 300u

// WS2812 init
void WS2812_init()
{
    // Init led_ctrl
    led_ctrl.num_leds = NUM_LEDS;
    led_ctrl.width = WIDTH;
    led_ctrl.height = HEIGHT;
    led_ctrl.brightness = LED_BRIGHTNESS;

    // Configure the PIO
    uint offset = pio_add_program(pio, &ws2812_program);
    ws2812_program_init(pio, sm, offset, WS2812_LED_IN, 800000, false);

    dma_chan = dma_claim_unused_channel(true);
    dma_channel_config cfg = dma_channel_get_default_config(dma_chan);
    channel_config_set_transfer_data_size(&cfg, DMA_SIZE_32);
    channel_config_set_read_increment(&cfg, true);
    channel_config_set_write_increment(&cfg, false);
    channel_config_set_dreq(&cfg, pio_get_dreq(pio, sm, true));
    dma_channel_configure(dma_chan, &cfg, &pio->txf[sm], dma_buf, NUM_LEDS, false);

    next_frame_allowed = get_absolute_time();
}

// Convert (x,y) position to LED index
static uint8_t pos_to_index(uint8_t x, uint8_t y) {
    return led_ctrl.width * x + y;
}

// Set a pixel at (x,y) with RGB color
void WS2812_set_pixel(uint8_t x, uint8_t y, uint8_t r, uint8_t g, uint8_t b) {
    if (x < led_ctrl.width && y < led_ctrl.height) {
        uint8_t index = pos_to_index(x, y);
        led_ctrl.leds[index].r = r > led_ctrl.brightness ? led_ctrl.brightness : r;
        led_ctrl.leds[index].g = g > led_ctrl.brightness ? led_ctrl.brightness : g;
        led_ctrl.leds[index].b = b > led_ctrl.brightness ? led_ctrl.brightness : b;
    }
}

// Clear all led_ctrl.leds (set to black)
void WS2812_clear() {
    for (int i = 0; i < NUM_LEDS; i++) {
        led_ctrl.leds[i].r = 0;
        led_ctrl.leds[i].g = 0;
        led_ctrl.leds[i].b = 0;
    }
}

void WS2812_wait_idle() {
    // Sleeps (WFE) rather than spins until the previous frame and its latch
    // gap are over; the DMA itself finishes earlier than that.
    sleep_until(next_frame_allowed);
    dma_channel_wait_for_finish_blocking(dma_chan);
}

static void start_frame() {
    dma_channel_set_read_addr(dma_chan, dma_buf, true);
    next_frame_allowed = make_timeout_time_us(WS2812_FRAME_US + WS2812_RESET_US);
}

// Update the LED strip with current colors. Returns as soon as the transfer
// has been started; the bits go out in the background.
void WS2812_show() {
    WS2812_wait_idle();
    for (int i = 0; i < NUM_LEDS; i++) {
        dma_buf[i] = (uint32_t)(led_ctrl.leds[i].r) << 24 | (uint32_t)(led_ctrl.leds[i].g) << 16 | (uint32_t)(led_ctrl.leds[i].b) << 8;
    }
    start_frame();
}

// Update the LED strip with current colors
void WS2812_show2(uint8_t r, uint8_t g, uint8_t b) {
    WS2812_wait_idle();
    uint32_t rgb = ((uint32_t)r << 24) | ((uint32_t)g << 16) | ((uint32_t)b << 8);
    for (int i = 0; i < NUM_LEDS; i++) {
        dma_buf[i] = rgb;
    }
    start_frame();
}
