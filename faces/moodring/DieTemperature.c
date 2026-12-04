/*****************************************************************************
* | File      	:   DieTemperature.c
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   RP2350 on-chip temperature sensor.
******************************************************************************/
#include "DieTemperature.h"

#include "hardware/adc.h"
#include "hardware/clocks.h"

// main.cpp stops clk_adc to save power (and the SDK restarts and main.cpp
// stops it again around every dormant sleep), so check before every use.
// It's fed from the 12 MHz crystal oscillator, which is always running and
// doesn't need the USB PLL (off when USB is disabled). That's below the
// ADC's 48 MHz maximum, so one conversion takes 8 us instead of 2 -- no
// matter for a temperature reading.
static void ensure_adc_clock(void) {
    if (clock_get_hz(clk_adc) != 0) return;
    clock_configure_int_divider(clk_adc, 0, CLOCKS_CLK_ADC_CTRL_AUXSRC_VALUE_XOSC_CLKSRC, XOSC_HZ, 1);
}

void die_temp_begin(void) {
    ensure_adc_clock();
    adc_init();
    adc_set_temp_sensor_enabled(true);
    adc_select_input(ADC_TEMPERATURE_CHANNEL_NUM);
}

void die_temp_end(void) {
    adc_set_temp_sensor_enabled(false);
    clock_stop(clk_adc);
}

float die_temp_read_c(void) {
    ensure_adc_clock();
    adc_select_input(ADC_TEMPERATURE_CHANNEL_NUM);
    uint16_t raw = adc_read();
    // Datasheet conversion: 0.706 V at 27 C, -1.721 mV per degree.
    float volts = raw * (3.3f / 4096.0f);
    return 27.0f - (volts - 0.706f) / 0.001721f;
}
