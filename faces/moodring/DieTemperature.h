/*****************************************************************************
* | File      	:   DieTemperature.h
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   RP2350 on-chip temperature sensor (ADC input 4 on the
*                   RP2350A), for MoodRingFace.
******************************************************************************/
#ifndef DIETEMPERATURE_H
#define DIETEMPERATURE_H

#ifdef __cplusplus
extern "C" {
#endif

// Powers the ADC and the sensor up / down. Kept off unless a Face needs it.
void die_temp_begin(void);
void die_temp_end(void);
// One reading in degrees C. Noisy (a few tenths) -- average it.
float die_temp_read_c(void);

#ifdef __cplusplus
}
#endif

#endif // DIETEMPERATURE_H
