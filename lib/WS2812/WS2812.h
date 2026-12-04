#ifndef WS2812_H
#define WS2812_H

#include "DEV_Config.h"
#include <stdio.h>
#include <stdlib.h>
#include "pico/stdlib.h"

#define NUM_LEDS 64
#define LED_BRIGHTNESS 10
#define WIDTH 8
#define HEIGHT 8

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} RGB;

typedef struct {
    uint16_t num_leds;    
    uint8_t brightness;    
    uint8_t width;         
    uint8_t height;        
    RGB leds[NUM_LEDS];
} LEDController;

void WS2812_init();
void WS2812_set_pixel(uint8_t x, uint8_t y, uint8_t r, uint8_t g, uint8_t b);
void WS2812_clear();
// Starts sending the current frame via DMA and returns immediately; waits
// first (sleeping, not spinning) if the previous frame is still going out.
void WS2812_show();
// Blocks until the last frame has been fully sent and latched. Call before
// stopping clocks (dormant sleep) so the LEDs aren't left mid-frame.
void WS2812_wait_idle();
void WS2812_show2(uint8_t r, uint8_t g, uint8_t b);

#endif // WS2812_H
