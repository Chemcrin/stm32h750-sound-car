#include "stm32h750xx.h"
#include "board.h"
volatile uint32_t ms;
static volatile int lease;
void SystemInit(void){
    PWR->CR3 &= ~PWR_CR3_SCUEN;
    SCB->CPACR|=0xfu<<20;
    SCB->VTOR=0x08000000;
    __DSB();__ISB();
}
void __libc_init_array(void){} /* 纯 C，无构造函数 */
void SysTick_Handler(void){
    ms++;
    if(lease>0&&!--lease){GPIOD->BSRR=1u<<30;GPIOC->BSRR=1u<<25;}
}
static GPIO_TypeDef *port(int p){return (GPIO_TypeDef *)(GPIOA_BASE+1024u*p);}
void out(int p,int n,int high){port(p)->BSRR=1u<<(high?n:n+16);}
void pin(int p,int n,int mode,int af){
    GPIO_TypeDef *g=port(p);
    int shift=4*(n%8);
    g->AFR[n/8]=(g->AFR[n/8]&~(15u<<shift))|((unsigned)af<<shift);
    g->OSPEEDR|=3u<<(2*n);
    g->MODER=(g->MODER&~(3u<<(2*n)))|((unsigned)mode<<(2*n));
}
static void print(const char *s){
    while(*s){while(!(USART1->ISR&(1<<7))){} USART1->TDR=*s++;}
}
static void number(int n){
    char s[14]={0};int i=13;
    if(n<0){print("-");n=-n;}
    do{s[--i]='0'+n%10;n/=10;}while(n);
    print(s+i);
}
int main(void){
    RCC->AHB4ENR|=31;RCC->APB2ENR|=RCC_APB2ENR_USART1EN;__DSB();
    motor_init();SysTick_Config(64000);
    pin(1,6,2,7);pin(1,7,2,7);GPIOB->PUPDR|=1u<<14;
    USART1->BRR=556;USART1->CR1=USART_CR1_UE|USART_CR1_TE|USART_CR1_RE;
    print("H750 bench v1 / f b t x\r\n");
    /* 先释放 EN，需外部上拉至模块允许电平 */
    GPIOE->OTYPER|=1<<12;GPIOC->OTYPER|=2;
    out(4,12,0);out(2,1,0);pin(4,12,1,0);pin(2,1,1,0);
    while(ms<20){}
    out(4,12,1);out(2,1,1);
    while(ms<70){}
    int ok[2]={0},dist[2]={-1,-1};
    for(int i=0;i<2;i++)ok[i]=tof_init(i);
    prepare();capture_init();
    uint32_t stamp[2]={0},report=0,started=0,sound=0,scan=0;
    Bearing b={0};
    int mode=0,l=0,r=0,fresh=0;
    for(;;){
        if(USART1->ISR&USART_ISR_ORE){USART1->ICR=USART_ICR_ORECF;mode=0;}
        if(USART1->ISR&USART_ISR_RXNE_RXFNE){
            int ch=USART1->RDR&255;
            if(ch!='\r'&&ch!='\n'){
                mode=0;drive(0,0);decide(b,0,0,0,&l,&r);
                if(ch=='f'||ch=='b'||ch=='t'){mode=ch;started=ms;}
            }
        }
        if(ms-scan>=6){
            scan=ms;
            for(int i=0;i<2;i++)if(ok[i]){
                int d=range_mm(i);
                if(d){dist[i]=d;stamp[i]=ms;}
            }
        }
        for(int i=0;i<2;i++)if(ms-stamp[i]>120)dist[i]=-2;
        if(ms-started>=(mode=='t'?1500u:400u)||dist[0]<=STOP_MM||dist[1]<=STOP_MM)mode=0;
        if(!mode){drive(0,0);l=r=0;}
        fresh=frame();
        if(fresh){sound=ms;b=locate();}
        if(ms-sound>75){b.valid=0;if(mode=='t')mode=0;}
        if(!mode||fresh||mode!='t'){
            decide(b,dist[0],dist[1],mode,&l,&r);
            __disable_irq();lease=65;drive(l,r);__enable_irq();
        }
        if(ms-report>=250){
            report=ms;
            print("init=");number(ok[0]);number(ok[1]);print(" F=");number(dist[0]);
            print(" B=");number(dist[1]);print(" age=");number(ms-sound);
            print(" deg=");number(b.angle);print(" Q=");number(b.quality);
            print(" valid=");number(b.valid);print(" LR=");number(l);print(",");number(r);
            print(" rms");
            for(int i=0;i<12;i++){print(" ");number(b.rms[i]);}
            print("\r\n");
        }
    }
}
