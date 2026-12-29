// g++ -fpermissive -w -Itest -Ilib/sterownik/src test/test.cpp -o /tmp/t && /tmp/t
#include "stm32f4xx.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <initializer_list>
TIM_TypeDef t1,t2,t3,t4; GPIO_TypeDef ga,gb,gc; RCC_t rcc; SYS_t sysc; EXTI_t ext;
#include "stepper.c"
#include "limits.c"
#include "analog.h"
static float g_grid; static bool g_alive=true;
float analog_value(analog_t){return g_grid;} bool analog_saturated(analog_t){return false;} bool analog_alive(){return g_alive;}
#define clampf hv_clampf
#include "hv.c"
#undef clampf
void pin_mode(GPIO_TypeDef*,uint32_t,pin_mode_t){} void pin_af(GPIO_TypeDef*,uint32_t,uint32_t){}
static int fails;
#define CHECK(c) do{ if(!(c)){printf("BLAD l.%d: %s\n",__LINE__,#c);fails++;} }while(0)
struct Sim{TIM_TypeDef*t;R*ccr;GPIO_TypeDef*g;int pin;void(*irq)();long edges;long last;long minT;bool lvl;} sim[3];
void sim_ug(TIM_TypeDef*t){t->aARR=t->ARR;for(auto&s:sim)if(s.t==t)t->aCCR=*s.ccr;t->CNT=0;}
long now;
void tick(){ now++;
  for(auto&s:sim){auto t=s.t; bool upd=false;
    if(t->CR1&1){ if(t->CNT>=t->aARR){t->CNT=0;t->aARR=t->ARR;t->aCCR=*s.ccr;t->SR|=1;upd=true;if(t->CR1&8)t->CR1&=~1;} else t->CNT=t->CNT+1; }
    bool l=t->CNT>=t->aCCR;
    if(l&&!s.lvl){s.edges++; if(s.last&&now-s.last<s.minT)s.minT=now-s.last; s.last=now;}
    s.lvl=l; if(l)s.g->IDR|=1u<<s.pin; else s.g->IDR&=~(1u<<s.pin);
    if(upd)s.irq(); }
  if(now%1000==0)limits_tick_1ms();
}
void reset(int m){sim[m].edges=0;sim[m].last=0;sim[m].minT=1<<30;}
long runidle(int m,long max=200000000){long a=now;while(stepper_busy((motor_t)m)&&now-a<max)tick();CHECK(!stepper_busy((motor_t)m));return now-a;}
int main(){
  t1.EGR.t=0;t2.EGR.t=&t2;t3.EGR.t=&t3;t4.EGR.t=&t4;ga.BSRR.g=&ga;gb.BSRR.g=&gb;gc.BSRR.g=&gc;
  sim[0]={&t2,&t2.CCR3,&gb,10,TIM2_IRQHandler};sim[1]={&t3,&t3.CCR1,&ga,6,TIM3_IRQHandler};sim[2]={&t4,&t4.CCR1,&gb,6,TIM4_IRQHandler};
  stepper_init(); limits_init(); CHECK((gb.ODR>>4)&1);
  CHECK(!stepper_move(MOTOR_1,10)); stepper_enable(true); CHECK(!((gb.ODR>>4)&1));
  // dokładna liczba kroków w wielu wariantach
  srand(1); int cases=0;
  int ns[]={1,2,3,4,5,7,10,50,199,200,201,1000,5000};
  for(int m=0;m<3;m++)for(int n:ns)for(float v:{16.f,50.f,800.f,5000.f,20000.f})for(float a:{100.f,2000.f,50000.f}){
    if(v<100&&n>200)continue; int d=rand()&1?1:-1; int p0=stepper_position((motor_t)m); reset(m);
    stepper_set_speed((motor_t)m,v);stepper_set_accel((motor_t)m,a);
    CHECK(stepper_move((motor_t)m,d*n)); runidle(m); for(int i=0;i<50;i++)tick();
    if(sim[m].edges!=n||stepper_position((motor_t)m)-p0!=d*n){printf("m%d n%d v%g a%g: impulsy %ld poz %d\n",m,n,v,a,sim[m].edges,stepper_position((motor_t)m)-p0);fails++;}
    if(sim[m].minT<(long)(1e6/v)-1){printf("za szybko %ld v%g\n",sim[m].minT,v);fails++;} cases++; }
  // czas ruchu wobec wzoru trapezu
  reset(0);stepper_set_speed(MOTOR_1,2000);stepper_set_accel(MOTOR_1,4000);stepper_move(MOTOR_1,4000);
  double T=runidle(0)/1e6, th=4000/2000.+2000/4000.; printf("czas %.3f s, teoria %.3f s\n",T,th); CHECK(fabs(T-th)<.05);
  // obroty i rpm
  {reset(0);int q0=stepper_position(MOTOR_1);stepper_set_rpm(MOTOR_1,60);CHECK(fabsf(S[0].target-STEPS_PER_REV)<.1f);
   CHECK(stepper_move_rev(MOTOR_1,-0.5f));runidle(0);CHECK(stepper_position(MOTOR_1)-q0==-(int)STEPS_PER_REV/2&&sim[0].edges==(long)STEPS_PER_REV/2);CHECK(!stepper_move_rev(MOTOR_1,NAN));}
  // trzy naraz
  int p[3];for(int m=0;m<3;m++){reset(m);p[m]=stepper_position((motor_t)m);stepper_set_speed((motor_t)m,1000*(m+1));CHECK(stepper_move((motor_t)m,500*(m+1)));}
  for(int m=0;m<3;m++)runidle(m); for(int m=0;m<3;m++)CHECK(sim[m].edges==500*(m+1)&&stepper_position((motor_t)m)-p[m]==500*(m+1));
  // abort w losowych chwilach: licznik = impulsy
  for(int k=0;k<3000;k++){reset(1);int q=stepper_position(MOTOR_2);stepper_set_speed(MOTOR_2,20000);stepper_set_accel(MOTOR_2,50000);
    stepper_run(MOTOR_2,1);int w=rand()%20000;while(w--)tick();stepper_abort(MOTOR_2);for(int i=0;i<60;i++)tick();
    if(stepper_position(MOTOR_2)-q!=sim[1].edges){printf("abort: %d vs %ld\n",stepper_position(MOTOR_2)-q,sim[1].edges);fails++;break;}}
  // run + stop + zmiana prędkości
  reset(2);int q=stepper_position(MOTOR_3);stepper_set_speed(MOTOR_3,3000);stepper_run(MOTOR_3,-1);CHECK(!stepper_move(MOTOR_3,5));
  for(long i=0;i<1000000;i++)tick();stepper_set_speed(MOTOR_3,500);for(long i=0;i<500000;i++)tick();stepper_stop(MOTOR_3);runidle(2);
  CHECK(q-stepper_position(MOTOR_3)==sim[2].edges);
  // krańcówka NC: IDR=0 zwarta (ok), 1 zadziałała
  limit_attach(LIMIT_1,MOTOR_1,-1);
  stepper_set_speed(MOTOR_1,1000);CHECK(stepper_run(MOTOR_1,-1));for(int i=0;i<300000;i++)tick();
  gb.IDR|=1<<8;EXTI9_5_IRQHandler();CHECK(!stepper_busy(MOTOR_1));CHECK(!stepper_move(MOTOR_1,-5));
  CHECK(stepper_move(MOTOR_1,50));runidle(0);gb.IDR&=~(1u<<8);for(int i=0;i<10000;i++)tick();CHECK(stepper_move(MOTOR_1,-5));runidle(0);
  // WN
  hv_set_charge(.2);hv_init();CHECK(!hv_enabled()&&!(t1.BDTR&TIM_BDTR_MOE));
  hv_set_charge(.2);for(int i=0;i<50;i++)hv_tick_1ms();CHECK(t1.CCR1==0);
  CHECK(hv_enable(true));CHECK(t1.CCR1==0);hv_set_charge(9);hv_set_transfer(-9);
  for(int i=0;i<3000;i++)hv_tick_1ms();CHECK(abs((int)t1.CCR1-2520)<=1);CHECK(abs((int)t1.CCR2-2520)<=1&&t1.CCR3==0);
  hv_set_transfer(.1);for(int i=0;i<3000;i++){hv_tick_1ms();if(t1.CCR2&&t1.CCR3){CHECK(!"oba TR");break;}}CHECK(t1.CCR3>830&&t1.CCR2==0);
  hv_set_charge(NAN);for(int i=0;i<3000;i++)hv_tick_1ms();CHECK(t1.CCR1==0);
  hv_set_charge(.2);g_grid=850;for(int i=0;i<25;i++)hv_tick_1ms();CHECK(hv_fault()==HV_FAULT_GRID&&!((gb.ODR>>1)&1)&&t1.CCR1==0&&!(t1.BDTR&TIM_BDTR_MOE));
  CHECK(!hv_enable(true));CHECK(!hv_clear_fault());g_grid=0;CHECK(hv_clear_fault()&&hv_enable(true));
  g_alive=false;for(int i=0;i<10;i++)hv_tick_1ms();CHECK(hv_fault()==HV_FAULT_ADC&&!hv_enabled());
  printf("%d ruchow, bledow: %d\n",cases,fails);return fails!=0;}
