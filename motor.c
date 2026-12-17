#include "board.h"
#include "stm32h750xx.h"
/* 新截图 A1/B1/A2/B2，端子顺序暂按左前、右前、左后、右后。 */
static const int pins[4][4]={{1,2,4,7},{4,8,4,9},{0,7,2,4},{2,5,1,0}};
void drive(int l,int r){
    static const int sign[]=POLARITY;
    volatile uint32_t *cc[]={&TIM4->CCR1,&TIM4->CCR2,&TIM3->CCR2,&TIM3->CCR3};
    static int prev_l,prev_r;
    if(l==prev_l&&r==prev_r&&(!l&&!r ? 1 : (GPIOD->ODR&(1<<14))!=0))return;
    prev_l=l;prev_r=r;
    out(3,14,0);out(2,9,0);
    for(int i=0;i<4;i++){
        int v=(i%2?r:l)*sign[i];
        const int *p=pins[i];
        out(p[0],p[1],v>0);out(p[2],p[3],v<0);
        *cc[i]=(v<0?-v:v)*32;
    }
    if(l||r){out(3,14,1);out(2,9,1);}
}
void motor_init(void){
    pin(3,14,1,0);pin(2,9,1,0);
    for(int i=0;i<4;i++)for(int j=0;j<4;j+=2)
        pin(pins[i][j],pins[i][j+1],1,0);
    RCC->APB1LENR|=RCC_APB1LENR_TIM3EN|RCC_APB1LENR_TIM4EN;
    __DSB();
    pin(3,12,2,2);pin(3,13,2,2);pin(2,7,2,2);pin(2,8,2,2);
    TIM4->CCMR1=0x6060;TIM4->CCER=0x11;
    TIM3->CCMR1=0x6000;TIM3->CCMR2=0x60;TIM3->CCER=0x110;
    TIM3->ARR=TIM4->ARR=3199;
    TIM3->CR1=TIM4->CR1=1;
    drive(0,0);
}
