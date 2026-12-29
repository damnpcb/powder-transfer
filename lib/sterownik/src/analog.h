/* Pomiary ciągłe: ADC1 + DMA, 480 cykli próbkowania, średnia z 16 próbek (ok. 2,6 ms).
 * Napięcie zasilania odczytywane z wewnętrznego VREFINT. */
#ifndef ANALOG_H
#define ANALOG_H
#include <stdint.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    AN_GRID = 0,    /* V, skala z rezystorów R151-R155 */
    AN_SR,          /* nieskalibrowane: R212 nieznany */
    AN_TR_CURRENT,  /* uA, skala z R472 */
    AN_TR_NEG,      /* nieskalibrowane */
    AN_CH_LIMIT,    /* V na pinie CN1-5 */
    AN_AUX,         /* V na A5 */
    AN_COUNT
} analog_t;

void     analog_init(void);
uint16_t analog_raw(analog_t c);                    /* 0..4095, średnia */
float    analog_volts(analog_t c);                  /* napięcie na pinie STM32 */
float    analog_value(analog_t c);                  /* volts * scale + offset */
bool     analog_saturated(analog_t c);              /* wejście na końcu zakresu */
void     analog_calibrate(analog_t c, float scale, float offset);
float    analog_vdda(void);
bool     analog_alive(void);                        /* wołać co ok. 1 ms: czy DMA pracuje */

#ifdef __cplusplus
}
#endif
#endif
