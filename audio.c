#include "stm32h750xx.h"
#include "board.h"
static SAI_Block_TypeDef *const sai[]={SAI1_Block_A,SAI1_Block_B,SAI2_Block_A,SAI2_Block_B,SAI3_Block_A,SAI3_Block_B};
static DMA_Stream_TypeDef *stream(int i){
    return (DMA_Stream_TypeDef *)(DMA1_Stream0_BASE+24u*i);
}
/* AXI SRAM，保持 D-cache 关闭。每半区 FFT_SIZE 对左右声道。 */
static volatile int32_t buf[6][4*FFT_SIZE];
static int ready;
void capture_init(void){
    static const int req[]={87,88,89,90,113,114};
    pin(4,4,2,6); pin(4,5,2,6); pin(4,6,2,6); pin(4,3,2,6);
    pin(3,11,2,10); pin(0,0,2,10); pin(3,1,2,6); pin(3,9,2,6);
    RCC->PLLCKSELR=16u<<RCC_PLLCKSELR_DIVM1_Pos;
    RCC->PLL1DIVR=63u|(1u<<9)|(7u<<16)|(7u<<24);
    RCC->PLLCFGR=RCC_PLLCFGR_DIVQ1EN|RCC_PLLCFGR_PLL1RGE_1;
    RCC->CR|=RCC_CR_PLL1ON;
    uint32_t start=ms;
    while(!(RCC->CR&RCC_CR_PLL1RDY))if(ms-start>20)return;
    RCC->AHB1ENR|=RCC_AHB1ENR_DMA1EN;
    RCC->APB2ENR|=RCC_APB2ENR_SAI1EN|RCC_APB2ENR_SAI2EN|RCC_APB2ENR_SAI3EN;
    __DSB();
    SAI1->GCR=1u<<4; /* SAI1 A 输出同步，SAI2/3 默认选择 SAI1 */
    for(int i=5;i>=0;i--){
        SAI_Block_TypeDef *s=sai[i];
        DMA_Stream_TypeDef *d=stream(i);
        ((DMAMUX_Channel_TypeDef *)(DMAMUX1_Channel0_BASE+4u*i))->CCR=req[i];
        d->PAR=(uint32_t)&s->DR;
        d->M0AR=(uint32_t)buf[i];
        d->NDTR=4*FFT_SIZE;
        d->CR=DMA_SxCR_MINC|DMA_SxCR_CIRC|DMA_SxCR_MSIZE_1|DMA_SxCR_PSIZE_1|DMA_SxCR_EN;
        /* I2S 32 bit 槽，上升沿采样，WS 提前一位 */
        s->FRCR=63|(31<<8)|SAI_xFRCR_FSDEF|SAI_xFRCR_FSOFF;
        s->SLOTR=(1<<8)|(3<<16);
        s->CR2=1;
        s->CR1=SAI_xCR1_DS|SAI_xCR1_CKSTR|SAI_xCR1_DMAEN|
            (i?3u|((i==1?1u:2u)<<10):1u|SAI_xCR1_NODIV|(31u<<20));
        s->CR1|=SAI_xCR1_SAIEN;
    }
    ready=1;
}
int frame(void){
    static int prev=-1;
    if(!ready)return 0;
    int half=stream(0)->NDTR<=2*FFT_SIZE;
    if(prev==half)return 0;
    for(int i=0;i<6;i++){
        if(sai[i]->SR&SAI_xSR_OVRUDR){ready=0;return 0;}
        if((stream(i)->NDTR<=2*FFT_SIZE)!=half)return 0;
    }
    prev=half;
    uint32_t t=ms;
    for(int i=0;i<6;i++)for(int j=0;j<2*FFT_SIZE;j++)
        audio[2*i+(j&1)][j/2]=buf[i][(half?0:2*FFT_SIZE)+j]>>16;
    for(int i=0;i<6;i++)if((stream(i)->NDTR<=2*FFT_SIZE)!=half)return 0;
    return ms-t<14;
}
