#include "stepper.h"
#include "limits.h"
#include "board.h"
#include <math.h>

/* Timer liczy co 1 us. PWM tryb 2: wyjście niskie od 0 do CCR, wysokie od CCR
 * do końca okresu. Krok kończy się więc na zdarzeniu UPDATE, a zatrzymany
 * timer (CNT = 0) zawsze zostawia STEP w stanie niskim. ARR i CCR są buforowane:
 * wartość wpisana w okresie k działa w okresie k+1. */
#define TICK_HZ   1000000.0f
#define MIN_SPS   16.0f                  /* 16-bitowy ARR przy 1 us */

typedef struct {
    TIM_TypeDef *tim;
    uint8_t ch;                          /* kanał 1..4 */
    IRQn_Type irq;
    GPIO_TypeDef *step_port; uint8_t step_pin, step_af;
    GPIO_TypeDef *dir_port;  uint8_t dir_pin;
    bool dir_invert;
} motor_hw_t;

static const motor_hw_t HW[MOTOR_COUNT] = {
    { TIM2, 3, TIM2_IRQn, GPIOB, 10, 1, GPIOA, 7, STEP1_DIR_INVERT },
    { TIM3, 1, TIM3_IRQn, GPIOA,  6, 2, GPIOB, 5, STEP2_DIR_INVERT },
    { TIM4, 1, TIM4_IRQn, GPIOB,  6, 2, GPIOC, 7, STEP3_DIR_INVERT },
};

typedef enum { M_IDLE, M_MOVE, M_RUN, M_STOP } mode_e;

typedef struct {
    volatile mode_e  mode;
    volatile int32_t pos;
    volatile int8_t  dir;
    volatile float   target;             /* zadana prędkość */
    float    accel;
    float    two_a;                      /* 2a bieżącego ruchu */
    float    v0;                         /* prędkość pierwszego i ostatniego kroku */
    float    v;                          /* prędkość ostatnio zaplanowanego kroku */
    uint32_t left;                       /* kroki jeszcze niezaplanowane (M_MOVE) */
} motor_state_t;

static motor_state_t S[MOTOR_COUNT];
static volatile bool s_enabled;

static bool valid(motor_t m) { return (unsigned)m < MOTOR_COUNT; }

static float clampf(float x, float lo, float hi)
{
    if (!(x >= lo)) return lo;           /* obejmuje też NaN */
    return x > hi ? hi : x;
}

static volatile uint32_t *ccr(const motor_hw_t *h) { return &h->tim->CCR1 + (h->ch - 1u); }

static void load_interval(const motor_hw_t *h, float v)
{
    uint32_t us = (uint32_t)(TICK_HZ / v + 0.5f);
    if (us < 2u * STEP_PULSE_US) us = 2u * STEP_PULSE_US;
    if (us > 65536u) us = 65536u;
    h->tim->ARR = us - 1u;
    *ccr(h) = us - STEP_PULSE_US;
}

/* Planuje kolejny krok. false = nie ma już czego planować. */
static bool plan_next(motor_t m)
{
    motor_state_t *s = &S[m];
    float v2 = s->v * s->v, target = s->target;

    if (s->mode == M_MOVE) {
        if (s->left == 0u) return false;
        if (v2 >= s->two_a * (float)s->left) target = s->v0;   /* czas hamować */
        s->left--;
    } else if (s->mode == M_STOP) {
        if (s->v <= s->v0) return false;
        target = s->v0;
    }

    if (target < s->v0) target = (target < MIN_SPS) ? MIN_SPS : target;
    if (s->v < target) {
        s->v = fminf(sqrtf(v2 + s->two_a), target);
    } else if (s->v > target) {
        float d = v2 - s->two_a;
        s->v = (d > target * target) ? sqrtf(d) : target;
    }
    load_interval(&HW[m], s->v);
    return true;
}

static void halt_timer(motor_t m)        /* wołać z zablokowanymi przerwaniami */
{
    const motor_hw_t *h = &HW[m];
    motor_state_t *s = &S[m];
    if (s->mode == M_IDLE) return;
    h->tim->CR1 &= ~TIM_CR1_CEN;
    /* Krok, którego zbocze już wyszło albo który czeka na przerwanie, też liczymy. */
    if (h->tim->SR & TIM_SR_UIF) s->pos += s->dir;
    if (pin_read(h->step_port, h->step_pin)) s->pos += s->dir;
    h->tim->CNT = 0;
    h->tim->SR = ~TIM_SR_UIF;
    s->mode = M_IDLE;
}

static bool start(motor_t m, int dir, mode_e mode, uint32_t steps)
{
    const motor_hw_t *h = &HW[m];
    motor_state_t *s = &S[m];
    bool ok = false;
    uint32_t lock = irq_lock();

    if (s_enabled && s->mode == M_IDLE && !limit_blocks(m, dir)) {
        s->dir = (int8_t)dir;
        s->left = steps;
        s->two_a = 2.0f * s->accel;
        s->v0 = clampf(sqrtf(s->two_a), MIN_SPS, s->target);
        s->v = s->v0;
        s->mode = mode;
        pin_write(h->dir_port, h->dir_pin, (dir > 0) != h->dir_invert);

        h->tim->CR1 &= ~TIM_CR1_OPM;
        h->tim->CNT = 0;
        if (mode == M_MOVE) s->left--;
        load_interval(h, s->v);          /* krok 1 */
        h->tim->EGR = TIM_EGR_UG;        /* przepisz do rejestrów aktywnych */
        h->tim->SR = ~TIM_SR_UIF;
        if (!plan_next(m)) h->tim->CR1 |= TIM_CR1_OPM;   /* krok 2 albo koniec */
        h->tim->CR1 |= TIM_CR1_CEN;
        ok = true;
    }
    irq_unlock(lock);
    return ok;
}

static void on_update(motor_t m)
{
    TIM_TypeDef *t = HW[m].tim;
    if (!(t->SR & TIM_SR_UIF)) return;
    t->SR = ~TIM_SR_UIF;
    if (S[m].mode == M_IDLE) return;
    S[m].pos += S[m].dir;
    if (!(t->CR1 & TIM_CR1_CEN)) { S[m].mode = M_IDLE; return; }
    if (!(t->CR1 & TIM_CR1_OPM) && !plan_next(m)) t->CR1 |= TIM_CR1_OPM;
}

void TIM2_IRQHandler(void) { on_update(MOTOR_1); }
void TIM3_IRQHandler(void) { on_update(MOTOR_2); }
void TIM4_IRQHandler(void) { on_update(MOTOR_3); }

void stepper_init(void)
{
    pin_write(GPIOB, 4, STEP_EN_ACTIVE_LOW);
    pin_mode(GPIOB, 4, PIN_OUT);
    s_enabled = false;

    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN | RCC_APB1ENR_TIM3EN | RCC_APB1ENR_TIM4EN;
    (void)RCC->APB1ENR;

    for (int i = 0; i < MOTOR_COUNT; i++) {
        const motor_hw_t *h = &HW[i];
        TIM_TypeDef *t = h->tim;
        S[i].mode = M_IDLE;
        S[i].target = STEP_DEFAULT_SPS;
        S[i].accel = STEP_DEFAULT_ACCEL;

        pin_write(h->dir_port, h->dir_pin, false);
        pin_mode(h->dir_port, h->dir_pin, PIN_OUT);

        t->CR1 = TIM_CR1_ARPE | TIM_CR1_URS;
        t->PSC = TIMER_CLOCK_HZ / 1000000u - 1u;
        t->ARR = 0xFFFFu;
        *ccr(h) = 0xFFFFu;
        uint32_t oc = (7u << 4) | (1u << 3);              /* PWM tryb 2, bufor CCR */
        if (h->ch == 1u) t->CCMR1 = oc; else t->CCMR2 = oc;
        t->CCER = 1u << (4u * (h->ch - 1u));
        t->EGR = TIM_EGR_UG;
        t->SR = 0;
        t->DIER = TIM_DIER_UIE;
        pin_af(h->step_port, h->step_pin, h->step_af);
        NVIC_SetPriority(h->irq, 1);
        NVIC_EnableIRQ(h->irq);
    }
}

void stepper_enable(bool on)
{
    if (!on) stepper_abort_all();
    s_enabled = on;
    pin_write(GPIOB, 4, on != (bool)STEP_EN_ACTIVE_LOW);
}

void stepper_set_speed(motor_t m, float v)
{
    if (valid(m)) S[m].target = clampf(v, MIN_SPS, STEP_MAX_SPS);
}

void stepper_set_rpm(motor_t m, float rpm)
{
    stepper_set_speed(m, rpm * (float)STEPS_PER_REV / 60.0f);
}

void stepper_set_accel(motor_t m, float a)
{
    if (valid(m)) S[m].accel = clampf(a, 1.0f, 1.0e6f);
}

bool stepper_move(motor_t m, int32_t steps)
{
    if (!valid(m)) return false;
    if (steps == 0) return S[m].mode == M_IDLE;
    uint32_t n = steps > 0 ? (uint32_t)steps : 0u - (uint32_t)steps;
    return start(m, steps > 0 ? 1 : -1, M_MOVE, n);
}

bool stepper_move_rev(motor_t m, float rev)
{
    float n = rev * (float)STEPS_PER_REV;
    if (!(fabsf(n) < 2.0e9f)) return false;              /* także NaN */
    return stepper_move(m, (int32_t)lroundf(n));
}

bool stepper_move_to(motor_t m, int32_t position)
{
    if (!valid(m) || S[m].mode != M_IDLE) return false;
    int64_t d = (int64_t)position - S[m].pos;
    if (d > INT32_MAX || d < INT32_MIN) return false;
    return stepper_move(m, (int32_t)d);
}

bool stepper_run(motor_t m, int dir)
{
    return valid(m) && dir != 0 && start(m, dir > 0 ? 1 : -1, M_RUN, 0);
}

void stepper_stop(motor_t m)
{
    if (!valid(m)) return;
    uint32_t lock = irq_lock();
    if (S[m].mode != M_IDLE) S[m].mode = M_STOP;
    irq_unlock(lock);
}

void stepper_abort(motor_t m)
{
    if (!valid(m)) return;
    uint32_t lock = irq_lock();
    halt_timer(m);
    irq_unlock(lock);
}

void stepper_abort_all(void)
{
    for (int i = 0; i < MOTOR_COUNT; i++) stepper_abort((motor_t)i);
}

bool stepper_busy(motor_t m) { return valid(m) && S[m].mode != M_IDLE; }

int stepper_direction(motor_t m) { return stepper_busy(m) ? S[m].dir : 0; }

int32_t stepper_position(motor_t m) { return valid(m) ? S[m].pos : 0; }

void stepper_set_position(motor_t m, int32_t p)
{
    if (!valid(m)) return;
    uint32_t lock = irq_lock();
    if (S[m].mode == M_IDLE) S[m].pos = p;
    irq_unlock(lock);
}
