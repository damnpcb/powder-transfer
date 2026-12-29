#include "analog.h"
#include "board.h"

#define N_CH    (AN_COUNT + 1)          /* + VREFINT */
#define N_AVG   16
#define VREFINT_CAL (*(const volatile uint16_t *)0x1FFF7A2Au)  /* pomiar fabryczny przy 3,3 V */

static volatile uint16_t s_buf[N_AVG][N_CH];
static const uint8_t ADC_CH[N_CH] = { 0, 1, 4, 8, 11, 10, 17 };
static float s_scale[AN_COUNT]  = { GRID_V_PER_V, 1.0f, TR_UA_PER_V, 1.0f, 1.0f, 1.0f };
static float s_offset[AN_COUNT];

void analog_init(void)
{
    pin_mode(GPIOA, 0, PIN_ANALOG);
    pin_mode(GPIOA, 1, PIN_ANALOG);
    pin_mode(GPIOA, 4, PIN_ANALOG);
    pin_mode(GPIOB, 0, PIN_ANALOG);
    pin_mode(GPIOC, 0, PIN_ANALOG);
    pin_mode(GPIOC, 1, PIN_ANALOG);

    RCC->AHB1ENR |= RCC_AHB1ENR_DMA2EN;
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
    (void)RCC->APB2ENR;

    DMA2_Stream0->CR = 0;                                    /* ADC1: strumień 0, kanał 0 */
    while (DMA2_Stream0->CR & DMA_SxCR_EN) { }
    DMA2->LIFCR = 0x3Du;
    DMA2_Stream0->PAR  = (uint32_t)&ADC1->DR;
    DMA2_Stream0->M0AR = (uint32_t)s_buf;
    DMA2_Stream0->NDTR = N_CH * N_AVG;
    DMA2_Stream0->CR = DMA_SxCR_MSIZE_0 | DMA_SxCR_PSIZE_0 | DMA_SxCR_MINC | DMA_SxCR_CIRC;
    DMA2_Stream0->CR |= DMA_SxCR_EN;

    ADC->CCR = ADC_CCR_ADCPRE_0 | ADC_CCR_TSVREFE;           /* 84/4 = 21 MHz, VREFINT */
    ADC1->CR1 = ADC_CR1_SCAN;
    ADC1->SMPR1 = 0x07FFFFFFu;                               /* 480 cykli wszędzie */
    ADC1->SMPR2 = 0x3FFFFFFFu;
    ADC1->SQR1 = (uint32_t)(N_CH - 1) << ADC_SQR1_L_Pos;
    ADC1->SQR2 = ADC_CH[6];
    ADC1->SQR3 = 0;
    for (uint32_t i = 0; i < 6u; i++) ADC1->SQR3 |= (uint32_t)ADC_CH[i] << (5u * i);
    ADC1->CR2 = ADC_CR2_ADON | ADC_CR2_CONT | ADC_CR2_DMA | ADC_CR2_DDS;
    delay_ms(1);                                             /* stabilizacja ADC i VREFINT */
    ADC1->CR2 |= ADC_CR2_SWSTART;
    delay_ms(5);                                             /* pierwszy pełny bufor */
}

static uint32_t sum(int c)
{
    uint32_t a = 0;
    for (int i = 0; i < N_AVG; i++) a += s_buf[i][c];
    return a;
}

uint16_t analog_raw(analog_t c)
{
    return (unsigned)c < AN_COUNT ? (uint16_t)(sum(c) / N_AVG) : 0u;
}

float analog_vdda(void)
{
    uint32_t ref = sum(N_CH - 1);
    if (ref == 0u) return 3.3f;
    float v = 3.3f * (float)VREFINT_CAL * (float)N_AVG / (float)ref;
    return (v > 2.0f && v < 4.0f) ? v : 3.3f;
}

float analog_volts(analog_t c)
{
    if ((unsigned)c >= AN_COUNT) return 0.0f;
    return (float)sum(c) * analog_vdda() / (4095.0f * N_AVG);
}

float analog_value(analog_t c)
{
    if ((unsigned)c >= AN_COUNT) return 0.0f;
    return analog_volts(c) * s_scale[c] + s_offset[c];
}

bool analog_alive(void)
{
    static uint32_t last;
    uint32_t now = DMA2_Stream0->NDTR;
    bool ok = (now != last);
    last = now;
    return ok;
}

bool analog_saturated(analog_t c) { return analog_raw(c) >= 4080u; }

void analog_calibrate(analog_t c, float scale, float offset)
{
    if ((unsigned)c >= AN_COUNT) return;
    s_scale[c] = scale;
    s_offset[c] = offset;
}
