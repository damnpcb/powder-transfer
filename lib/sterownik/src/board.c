#include "board.h"
#include "hv.h"
#include "limits.h"

static volatile uint32_t s_ms;

void pin_mode(GPIO_TypeDef *port, uint32_t pin, pin_mode_t mode)
{
    uint32_t m = (mode == PIN_OUT) ? 1u : (mode == PIN_ANALOG) ? 3u : 0u;
    uint32_t s = irq_lock();
    port->PUPDR = (port->PUPDR & ~(3u << (2u * pin)))
                | ((mode == PIN_IN_PULLUP ? 1u : 0u) << (2u * pin));
    port->OTYPER &= ~(1u << pin);
    port->MODER = (port->MODER & ~(3u << (2u * pin))) | (m << (2u * pin));
    irq_unlock(s);
}

void pin_af(GPIO_TypeDef *port, uint32_t pin, uint32_t af)
{
    uint32_t i = pin >> 3, sh = 4u * (pin & 7u);
    uint32_t s = irq_lock();
    port->AFR[i] = (port->AFR[i] & ~(15u << sh)) | (af << sh);
    port->OTYPER &= ~(1u << pin);
    port->PUPDR &= ~(3u << (2u * pin));
    port->MODER = (port->MODER & ~(3u << (2u * pin))) | (2u << (2u * pin));
    irq_unlock(s);
}

static void clock_84mhz(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    (void)RCC->APB1ENR;
    PWR->CR = (PWR->CR & ~PWR_CR_VOS) | PWR_CR_VOS_1;      /* Scale 2: do 84 MHz */

    FLASH->ACR = FLASH_ACR_LATENCY_2WS | FLASH_ACR_PRFTEN | FLASH_ACR_ICEN | FLASH_ACR_DCEN;
    while ((FLASH->ACR & FLASH_ACR_LATENCY) != FLASH_ACR_LATENCY_2WS) { }

    RCC->CR |= RCC_CR_HSION;
    while (!(RCC->CR & RCC_CR_HSIRDY)) { }
    RCC->CFGR &= ~RCC_CFGR_SW;
    while (RCC->CFGR & RCC_CFGR_SWS) { }
    RCC->CR &= ~RCC_CR_PLLON;
    while (RCC->CR & RCC_CR_PLLRDY) { }
    /* HSI 16 MHz / 16 * 336 / 4 = 84 MHz */
    RCC->PLLCFGR = 16u | (336u << RCC_PLLCFGR_PLLN_Pos) | (1u << RCC_PLLCFGR_PLLP_Pos)
                 | (7u << RCC_PLLCFGR_PLLQ_Pos);
    RCC->CR |= RCC_CR_PLLON;
    while (!(RCC->CR & RCC_CR_PLLRDY)) { }
    /* AHB 84, APB1 42 (timery 84), APB2 84 MHz */
    RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2))
              | RCC_CFGR_PPRE1_DIV2;
    RCC->CFGR |= RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) { }
    SystemCoreClockUpdate();
}

void board_init(void)
{
    clock_84mhz();
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOBEN | RCC_AHB1ENR_GPIOCEN;
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
    (void)RCC->APB2ENR;

    pin_write(GPIOA, 5, false);
    pin_mode(GPIOA, 5, PIN_OUT);
    pin_mode(GPIOC, 13, PIN_IN);     /* B1 ma podciąganie na płytce */

    SysTick_Config(SystemCoreClock / 1000u);
    NVIC_SetPriority(SysTick_IRQn, 2);
}

uint32_t millis(void) { return s_ms; }

void delay_ms(uint32_t ms)
{
    uint32_t t0 = s_ms;
    while (s_ms - t0 < ms) { }
}

void board_led(bool on) { pin_write(GPIOA, 5, on); }
bool board_button(void) { return !pin_read(GPIOC, 13); }

void board_watchdog_start(void)
{
    IWDG->KR = 0xCCCCu;
    IWDG->KR = 0x5555u;
    IWDG->PR = 3u;                       /* LSI ok. 32 kHz / 32 = 1 kHz */
    IWDG->RLR = WATCHDOG_MS;
    while (IWDG->SR) { }
    IWDG->KR = 0xAAAAu;
}

void board_watchdog_kick(void) { IWDG->KR = 0xAAAAu; }

void SysTick_Handler(void)
{
    s_ms++;
    limits_tick_1ms();
    hv_tick_1ms();
}

/* Każdy błąd procesora najpierw wyłącza WN. */
static void fault_stop(void)
{
    __disable_irq();
    hv_force_off();
    for (;;) { }
}
void HardFault_Handler(void)  { fault_stop(); }
void MemManage_Handler(void)  { fault_stop(); }
void BusFault_Handler(void)   { fault_stop(); }
void UsageFault_Handler(void) { fault_stop(); }
