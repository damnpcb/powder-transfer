/* Sterowanie płytą WN Brother LV1241-001 (otwarta pętla, bez sekwencji).
 * Wypełnienia 0.0 .. 1.0, przycinane do limitów HV_MAX_* i zmieniane z rampą. */
#ifndef HV_H
#define HV_H
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef enum { HV_OK = 0, HV_FAULT_GRID, HV_FAULT_STOP, HV_FAULT_ADC } hv_fault_t;

void       hv_init(void);                /* po analog_init(); wszystko wyłączone */
bool       hv_enable(bool on);           /* zasilanie VB; true = polecenie przyjęte */
bool       hv_enabled(void);

void       hv_set_charge(float duty);    /* drut koronowy */
void       hv_set_transfer(float duty);  /* < 0: TR(-), > 0: TR(+); nigdy oba naraz */
void       hv_set_sr(float duty);        /* UWAGA: więcej = NIŻSZE napięcie SR/DEV */

float      hv_get_charge(void);          /* aktualne wypełnienie, po rampie */
float      hv_get_transfer(void);
float      hv_get_sr(void);

void       hv_force_off(void);           /* natychmiast, bez rampy */
hv_fault_t hv_fault(void);
bool       hv_clear_fault(void);         /* false, gdy przyczyna nadal trwa */
void       hv_tick_1ms(void);            /* wołane z SysTick */

#ifdef __cplusplus
}
#endif
#endif
