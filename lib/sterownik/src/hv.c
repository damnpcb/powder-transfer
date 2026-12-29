#include "hv.h"
#include "analog.h"
#include "board.h"

#define ARR_VAL   (TIMER_CLOCK_HZ / HV_PWM_HZ - 1u)
#if (TIMER_CLOCK_HZ / HV_PWM_HZ) > 65536u
#error "HV_PWM_HZ za niskie dla 16-bitowego TIM1"
#endif

static volatile float s_set_ch, s_set_tr, s_set_sr;     /* zadane */
static volatile float s_ch, s_tr, s_sr;                 /* aktualne */
static volatile bool s_ready, s_on;
static volatile hv_fault_t s_fault;
static uint32_t s_trip_ms, s_stale_ms;

static float clampf(float x, float lo, float hi)
{
    if (x != x) return 0.0f;                            /* NaN */
    return x < lo ? lo : (x > hi ? hi : x);
}

static float ramp(float now, float set)
{
    const float d = HV_RAMP_PER_S / 1000.0f;
    if (set > now + d) return now + d;
    if (set < now - d) return now - d;
    return set;
}

static void write_pwm(void)
{
    const float n = (float)(ARR_VAL + 1u);
    TIM1->CCR1 = (uint32_t)(s_ch * n);
    TIM1->CCR2 = s_tr < 0.0f ? (uint32_t)(-s_tr * n) : 0u;
    TIM1->CCR3 = s_tr > 0.0f ? (uint32_t)(s_tr * n) : 0u;
    TIM1->CCR4 = (uint32_t)(s_sr * n);
}

void hv_init(void)
{
    s_ready = false;
    pin_write(GPIOB, 1, false);
    pin_mode(GPIOB, 1, PIN_OUT);

    RCC->APB2ENR |= RCC_APB2ENR_TIM1EN;
    (void)RCC->APB2ENR;
    TIM1->CR1 = TIM_CR1_ARPE;
    TIM1->PSC = 0;
    TIM1->ARR = ARR_VAL;
    TIM1->CCR1 = TIM1->CCR2 = TIM1->CCR3 = TIM1->CCR4 = 0;
    TIM1->CCMR1 = 0x6868u;                              /* PWM tryb 1, bufor CCR */
    TIM1->CCMR2 = 0x6868u;
    TIM1->CR2 = 0;                                      /* stan spoczynkowy: niski */
    TIM1->CCER = TIM_CCER_CC1E | TIM_CCER_CC2E | TIM_CCER_CC3E | TIM_CCER_CC4E;
    /* OSSI/OSSR: przy MOE=0 wyjścia są trzymane w stanie niskim, a nie w powietrzu */
    uint32_t bdtr = TIM_BDTR_OSSI | TIM_BDTR_OSSR;
#if HV_USE_BREAK
    pin_af(GPIOB, 12, 1);
    GPIOB->PUPDR |= 1u << 24;                           /* podciąganie: przerwa = STOP */
    bdtr |= TIM_BDTR_BKE | TIM_BDTR_BKP;
#endif
    TIM1->BDTR = bdtr;
    TIM1->EGR = TIM_EGR_UG;
    TIM1->SR = 0;
    TIM1->CR1 |= TIM_CR1_CEN;
    for (uint32_t p = 8; p <= 11u; p++) pin_af(GPIOA, p, 1);

    s_fault = HV_OK;
    s_on = false;
    s_ready = true;
}

void hv_force_off(void)
{
    uint32_t l = irq_lock();
    if (s_ready) {
        TIM1->BDTR &= ~TIM_BDTR_MOE;
        pin_write(GPIOB, 1, false);
        s_on = false;
        s_set_ch = s_set_tr = s_set_sr = 0.0f;
        s_ch = s_tr = s_sr = 0.0f;
        write_pwm();
        TIM1->EGR = TIM_EGR_UG;
    }
    irq_unlock(l);
}

static void trip(hv_fault_t f) { hv_force_off(); s_fault = f; }

bool hv_enable(bool on)
{
    if (!on) { hv_force_off(); return true; }
    if (!s_ready) return false;
    bool ok = false;
    uint32_t l = irq_lock();
    if (s_on) ok = true;
    else if (s_fault == HV_OK) {
        s_set_ch = s_set_tr = s_set_sr = 0.0f;          /* zawsze start od zera */
        TIM1->BDTR |= TIM_BDTR_MOE;
        if (TIM1->BDTR & TIM_BDTR_MOE) {
            pin_write(GPIOB, 1, true);
            s_on = true;
            ok = true;
        } else s_fault = HV_FAULT_STOP;
    }
    irq_unlock(l);
    return ok;
}

bool hv_enabled(void) { return s_on; }

static void set_if_on(volatile float *dst, float v)
{
    uint32_t l = irq_lock();
    if (s_on) *dst = v;
    irq_unlock(l);
}

void hv_set_charge(float d)   { set_if_on(&s_set_ch, clampf(d, 0.0f, HV_MAX_CHARGE)); }
void hv_set_transfer(float d) { set_if_on(&s_set_tr, clampf(d, -HV_MAX_TR_NEG, HV_MAX_TR_POS)); }
void hv_set_sr(float d)       { set_if_on(&s_set_sr, clampf(d, 0.0f, HV_MAX_SR)); }

float hv_get_charge(void)   { return s_ch; }
float hv_get_transfer(void) { return s_tr; }
float hv_get_sr(void)       { return s_sr; }
hv_fault_t hv_fault(void)   { return s_fault; }

static bool grid_too_high(void)
{
    return analog_value(AN_GRID) > HV_GRID_TRIP_V || analog_saturated(AN_GRID);
}

bool hv_clear_fault(void)
{
#if HV_USE_BREAK
    if (pin_read(GPIOB, 12)) return false;
    TIM1->SR = ~TIM_SR_BIF;
#endif
    if (grid_too_high()) return false;
    s_trip_ms = s_stale_ms = 0;
    s_fault = HV_OK;
    return true;
}

void hv_tick_1ms(void)
{
    if (!s_ready || !s_on) return;
    if (!(TIM1->BDTR & TIM_BDTR_MOE)) { trip(HV_FAULT_STOP); return; }

    /* Bez działającego ADC nie ma zabezpieczenia, więc WN też musi zgasnąć. */
    if (analog_alive()) s_stale_ms = 0;
    else if (++s_stale_ms >= 5u) { trip(HV_FAULT_ADC); return; }

    if (grid_too_high()) {
        if (++s_trip_ms >= HV_GRID_TRIP_MS) { trip(HV_FAULT_GRID); return; }
    } else s_trip_ms = 0;

    s_ch = ramp(s_ch, s_set_ch);
    s_tr = ramp(s_tr, s_set_tr);                        /* zmiana znaku przechodzi przez 0 */
    s_sr = ramp(s_sr, s_set_sr);
    write_pwm();
}
