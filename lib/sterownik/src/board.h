#ifndef BOARD_H
#define BOARD_H
#include <stdint.h>
#include <stdbool.h>
#include "stm32f4xx.h"
#include "app_config.h"
#ifdef __cplusplus
extern "C" {
#endif

#define TIMER_CLOCK_HZ 84000000u

void     board_init(void);           /* zegar 84 MHz (HSI+PLL), GPIO, SysTick 1 ms */
uint32_t millis(void);
void     delay_ms(uint32_t ms);
void     board_watchdog_start(void); /* po uruchomieniu nie da się go wyłączyć */
void     board_watchdog_kick(void);
void     board_led(bool on);         /* LD2 */
bool     board_button(void);         /* B1, true = wciśnięty */

typedef enum { PIN_IN, PIN_IN_PULLUP, PIN_OUT, PIN_ANALOG } pin_mode_t;
void     pin_mode(GPIO_TypeDef *port, uint32_t pin, pin_mode_t mode);
void     pin_af(GPIO_TypeDef *port, uint32_t pin, uint32_t af);
static inline void pin_write(GPIO_TypeDef *p, uint32_t pin, bool v)
{ p->BSRR = v ? (1u << pin) : (1u << (pin + 16u)); }
static inline bool pin_read(GPIO_TypeDef *p, uint32_t pin)
{ return (p->IDR >> pin) & 1u; }

static inline uint32_t irq_lock(void) { uint32_t s = __get_PRIMASK(); __disable_irq(); return s; }
static inline void irq_unlock(uint32_t s) { __set_PRIMASK(s); }

#ifdef __cplusplus
}
#endif
#endif
