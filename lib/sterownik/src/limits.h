/* Dwie krańcówki. Przypisana do silnika zatrzymuje go od razu w przerwaniu
 * i blokuje ruch w swoim kierunku; odjazd w drugą stronę jest dozwolony. */
#ifndef LIMITS_H
#define LIMITS_H
#include <stdbool.h>
#include "stepper.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef enum { LIMIT_1 = 0, LIMIT_2, LIMIT_COUNT } limit_t;

void limits_init(void);
void limit_attach(limit_t l, motor_t m, int dir);  /* dir: który kierunek najeżdża (+1/-1) */
void limit_detach(limit_t l);
bool limit_active(limit_t l);                      /* stan po filtrze drgań */
bool limit_raw(limit_t l);                         /* stan chwilowy pinu */
bool limit_blocks(motor_t m, int dir);
void limits_tick_1ms(void);                        /* wołane z SysTick */

#ifdef __cplusplus
}
#endif
#endif
