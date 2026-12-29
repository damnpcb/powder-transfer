/* Trzy silniki STEP/DIR. Impulsy robi sprzętowo timer, a przerwanie liczy
 * kroki i wyznacza rampę trapezową. Funkcje nie blokują programu. */
#ifndef STEPPER_H
#define STEPPER_H
#include <stdint.h>
#include <stdbool.h>
#include "app_config.h"          /* STEPS_PER_REV */
#ifdef __cplusplus
extern "C" {
#endif

typedef enum { MOTOR_1 = 0, MOTOR_2, MOTOR_3, MOTOR_COUNT } motor_t;

void    stepper_init(void);                    /* sterowniki pozostają wyłączone */
void    stepper_enable(bool on);               /* wspólny EN; false zatrzymuje silniki */
void    stepper_set_speed(motor_t m, float steps_per_s);   /* 16 .. STEP_MAX_SPS */
void    stepper_set_rpm(motor_t m, float rpm);             /* wg STEPS_PER_REV */
void    stepper_set_accel(motor_t m, float steps_per_s2);  /* działa od następnego ruchu */

/* Zwracają false, gdy silnik już jedzie, EN jest wyłączone
 * lub krańcówka blokuje ten kierunek. */
bool    stepper_move(motor_t m, int32_t steps);            /* względnie, znak = kierunek */
bool    stepper_move_rev(motor_t m, float revolutions);    /* obroty wału, np. -0.5 */
bool    stepper_move_to(motor_t m, int32_t position);      /* bezwzględnie */
bool    stepper_run(motor_t m, int dir);                   /* ciągle: dir > 0 lub < 0 */

void    stepper_stop(motor_t m);               /* z hamowaniem */
void    stepper_abort(motor_t m);              /* natychmiast, możliwa utrata kroków */
void    stepper_abort_all(void);

bool    stepper_busy(motor_t m);
int     stepper_direction(motor_t m);          /* -1, 0 (stoi), +1 */
int32_t stepper_position(motor_t m);
void    stepper_set_position(motor_t m, int32_t position); /* tylko gdy stoi */

#ifdef __cplusplus
}
#endif
#endif
