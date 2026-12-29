// Atrapa rejestrów do testów na PC (C++), nie dla STM32.
#pragma once
#include <stdint.h>
typedef volatile uint32_t R;
struct TIM_TypeDef; void sim_ug(TIM_TypeDef*);
struct Egr { TIM_TypeDef *t; void operator=(uint32_t){ if(t) sim_ug(t);} };
struct TIM_TypeDef { R CR1,CR2,DIER,SR; Egr EGR; R CCMR1,CCMR2,CCER,CNT,PSC,ARR,CCR1,CCR2,CCR3,CCR4,BDTR; uint32_t aARR,aCCR; };
struct GPIO_TypeDef; struct Bsrr{ GPIO_TypeDef*g; void operator=(uint32_t v); };
struct GPIO_TypeDef { R MODER,OTYPER,PUPDR,IDR,ODR,AFR[2]; Bsrr BSRR; };
inline void Bsrr::operator=(uint32_t v){ g->ODR=(g->ODR|(v&0xffff))&~(v>>16); }
struct RCC_t{R AHB1ENR,APB1ENR,APB2ENR;}; struct SYS_t{R EXTICR[4];}; struct EXTI_t{R RTSR,FTSR,PR,IMR;};
extern TIM_TypeDef t1,t2,t3,t4; extern GPIO_TypeDef ga,gb,gc; extern RCC_t rcc; extern SYS_t sysc; extern EXTI_t ext;
#define TIM1 (&t1)
#define TIM2 (&t2)
#define TIM3 (&t3)
#define TIM4 (&t4)
#define GPIOA (&ga)
#define GPIOB (&gb)
#define GPIOC (&gc)
#define RCC (&rcc)
#define SYSCFG (&sysc)
#define EXTI (&ext)
enum IRQn_Type{TIM2_IRQn,TIM3_IRQn,TIM4_IRQn,EXTI9_5_IRQn};
inline void NVIC_SetPriority(IRQn_Type,int){} inline void NVIC_EnableIRQ(IRQn_Type){}
inline uint32_t __get_PRIMASK(){return 0;} inline void __set_PRIMASK(uint32_t){} inline void __disable_irq(){}
enum{TIM_CR1_CEN=1,TIM_CR1_URS=4,TIM_CR1_OPM=8,TIM_CR1_ARPE=128,TIM_SR_UIF=1,TIM_EGR_UG=1,TIM_DIER_UIE=1,
RCC_APB1ENR_TIM2EN=1,RCC_APB1ENR_TIM3EN=2,RCC_APB1ENR_TIM4EN=4,RCC_APB2ENR_TIM1EN=1,
TIM_CCER_CC1E=1,TIM_CCER_CC2E=16,TIM_CCER_CC3E=256,TIM_CCER_CC4E=4096,TIM_BDTR_OSSI=1024,TIM_BDTR_OSSR=2048,TIM_BDTR_MOE=32768};
