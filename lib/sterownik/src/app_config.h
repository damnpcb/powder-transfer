/* Cała konfiguracja sprzętu w jednym miejscu. */
#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/* ---------- Silniki krokowe (STEP/DIR/EN) ----------
 * STEP1 PB10 (D6, TIM2_CH3)   DIR1 PA7 (D11)
 * STEP2 PA6  (D12, TIM3_CH1)  DIR2 PB5 (D4)
 * STEP3 PB6  (D10, TIM4_CH1)  DIR3 PC7 (D9)
 * EN    PB4  (D5) wspólne dla trzech sterowników */
/* Silnik 17HS4023 (200 kroków/obr.) + BTT TMC2208 v3.0 w trybie STEP/DIR.
 * MS1=MS2=GND: 1/8 kroku. MS1=MS2=3,3V: 1/16 (wtedy MICROSTEPS 16). */
#define MOTOR_FULL_STEPS     200u
#define MICROSTEPS           8u
#define STEPS_PER_REV        (MOTOR_FULL_STEPS * MICROSTEPS)
#define STEP_PULSE_US        5u       /* szerokość impulsu STEP */
#define STEP_MAX_SPS         20000.0f /* górny limit prędkości, kroki/s */
#define STEP_EN_ACTIVE_LOW   1        /* 1: EN=0 włącza sterownik (A4988, DRV8825, TMC) */
#define STEP_DEFAULT_SPS     1600.0f  /* 60 obr./min przy 1/8 */
#define STEP_DEFAULT_ACCEL   4000.0f  /* kroki/s^2 */
#define STEP1_DIR_INVERT     0
#define STEP2_DIR_INVERT     0
#define STEP3_DIR_INVERT     0

/* ---------- Krańcówki ----------
 * LIMIT1 PB8 (D15), LIMIT2 PB9 (D14). Styk NC do GND, podciąganie wewnętrzne:
 * stan wysoki = zadziałała ALBO przerwany przewód. */
#define LIMIT_ACTIVE_HIGH    1        /* 1: styk NC do GND, 0: styk NO do GND */
#define LIMIT_DEBOUNCE_MS    5u

/* ---------- Płyta WN: PWM na TIM1 ----------
 * PA8  (D7)       -> CN1-9   CHARGE
 * PA9  (D8)       -> CN1-7   TR(-)
 * PA10 (D2)       -> CN1-6   TR(+)
 * PA11 (CN10-14)  -> CN1-14  SR/DEV (działa odwrotnie: więcej PWM = niższe SR)
 * PB1  (CN10-24)  -> CN1-10  załączenie VB
 * Każda linia przez rezystor szeregowy 1 kOhm. */
#define HV_PWM_HZ            10000u
#define HV_MAX_CHARGE        0.30f    /* limity wypełnienia 0..1; ostrożne na start */
#define HV_MAX_TR_NEG        0.30f
#define HV_MAX_TR_POS        0.30f
#define HV_MAX_SR            1.00f
#define HV_RAMP_PER_S        0.50f    /* najszybsza zmiana wypełnienia na sekundę */
#define HV_GRID_TRIP_V       800.0f   /* wyłącz WN powyżej tego napięcia siatki */
#define HV_GRID_TRIP_MS      20u
#define HV_USE_BREAK         0        /* 1: sprzętowy STOP na PB12 (CN10-16), styk NC do GND */

/* ---------- ADC (każde wejście: 10k szeregowo, 10nF do GND, diody BAT54S) ----------
 * PA0 (A0) <- CN1-8   napięcie siatki GRID
 * PA1 (A1) <- CN1-13  pomiar SR
 * PA4 (A2) <- CN1-11  prąd TR
 * PB0 (A3) <- CN1-12  napięcie TR(-)
 * PC1 (A4) <- CN1-5   sygnał ograniczenia prądu CHARGE (maks. ok. 0,7 V)
 * PC0 (A5)            wejście wolne */
#define GRID_V_PER_V         263.2f   /* (3*560k + 470k + 8,2k) / 8,2k */
#define TR_UA_PER_V          14.7f    /* 1 V na R472 = 68k */

/* Watchdog: reset, gdy board_watchdog_kick() nie przyjdzie na czas. */
#define WATCHDOG_MS          500u

#endif
