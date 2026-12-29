#include "limits.h"
#include "board.h"

static const uint8_t PIN[LIMIT_COUNT] = { 8, 9 };            /* PB8, PB9 */
static struct { motor_t m; int dir; bool used; } s_map[LIMIT_COUNT];
static volatile bool s_state[LIMIT_COUNT];
static uint8_t s_cnt[LIMIT_COUNT];

bool limit_raw(limit_t l)
{
    return (unsigned)l < LIMIT_COUNT && pin_read(GPIOB, PIN[l]) == (bool)LIMIT_ACTIVE_HIGH;
}

bool limit_active(limit_t l) { return (unsigned)l < LIMIT_COUNT && s_state[l]; }

bool limit_blocks(motor_t m, int dir)
{
    for (int i = 0; i < LIMIT_COUNT; i++)
        if (s_map[i].used && s_map[i].m == m && s_map[i].dir == dir
            && (s_state[i] || limit_raw((limit_t)i))) return true;
    return false;
}

static void stop_if_hit(void)
{
    for (int i = 0; i < LIMIT_COUNT; i++) {
        if (!s_map[i].used || !limit_raw((limit_t)i)) continue;
        if (stepper_direction(s_map[i].m) == s_map[i].dir) stepper_abort(s_map[i].m);
    }
}

void limits_init(void)
{
    for (int i = 0; i < LIMIT_COUNT; i++) pin_mode(GPIOB, PIN[i], PIN_IN_PULLUP);
    for (volatile int d = 0; d < 1000; d++) { }              /* ustalenie poziomu */
    for (int i = 0; i < LIMIT_COUNT; i++) s_state[i] = limit_raw((limit_t)i);

    SYSCFG->EXTICR[2] = (SYSCFG->EXTICR[2] & ~0xFFu) | 0x11u; /* EXTI8, EXTI9 -> port B */
    EXTI->RTSR |= 3u << 8;
    EXTI->FTSR |= 3u << 8;
    EXTI->PR = 3u << 8;
    EXTI->IMR |= 3u << 8;
    NVIC_SetPriority(EXTI9_5_IRQn, 1);
    NVIC_EnableIRQ(EXTI9_5_IRQn);
}

void limit_attach(limit_t l, motor_t m, int dir)
{
    if ((unsigned)l >= LIMIT_COUNT || (unsigned)m >= MOTOR_COUNT || dir == 0) return;
    uint32_t s = irq_lock();
    s_map[l].m = m;
    s_map[l].dir = dir > 0 ? 1 : -1;
    s_map[l].used = true;
    stop_if_hit();
    irq_unlock(s);
}

void limit_detach(limit_t l)
{
    if ((unsigned)l < LIMIT_COUNT) s_map[l].used = false;
}

void EXTI9_5_IRQHandler(void)
{
    EXTI->PR = 3u << 8;
    /* Krótkie potwierdzenie (kilka us), żeby nie reagować na pojedynczą szpilkę. */
    for (volatile int d = 0; d < 40; d++) { }
    stop_if_hit();
}

void limits_tick_1ms(void)
{
    for (int i = 0; i < LIMIT_COUNT; i++) {
        if (limit_raw((limit_t)i) == s_state[i]) s_cnt[i] = 0;
        else if (++s_cnt[i] >= LIMIT_DEBOUNCE_MS) { s_state[i] = !s_state[i]; s_cnt[i] = 0; }
    }
    uint32_t s = irq_lock();
    stop_if_hit();                                           /* drugie zabezpieczenie */
    irq_unlock(s);
}
