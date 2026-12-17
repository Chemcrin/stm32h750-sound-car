/* 初始化与 tuning.inc 参考 Adafruit CircuitPython VL53L0X 3.6.19
 * Copyright 2017 Tony DiCola for Adafruit Industries, MIT，见 LICENSE-VL53.txt。
 * 两条独立开漏总线，主循环串行访问，禁止中断重入。 */
#include "board.h"
#include "stm32h750xx.h"
static int clk,dat,err;
static void wait_bus(void){for(int i=0;i<100;i++)__NOP();}
static void line(int n,int v){out(0,n,v);wait_bus();}
static int read_pin(int n){return (GPIOA->IDR>>n)&1;}
static void high(void){
    line(clk,1);
    for(int i=0;i<500;i++)if(read_pin(clk))return;
    err=1;
}
static int bit(int b){
    line(dat,b);high();int v=read_pin(dat);line(clk,0);return v;
}
static void send(int b){
    for(int m=128;m;m>>=1)bit(b&m);
    if(bit(1))err=1;
}
static void start(int addr){
    line(dat,1);high();if(!read_pin(dat))err=1;
    line(dat,0);line(clk,0);send(addr);
}
static void stop(void){line(dat,0);high();line(dat,1);}
static void wr(int reg,int val){
    if(err)return;
    start(0x52);send(reg);send(val);stop();
}
static int rd(int reg){
    if(err)return 0;
    start(0x52);send(reg);start(0x53);
    int v=0;
    for(int i=0;i<8;i++)v=v*2+bit(1);
    bit(1);stop();return v;
}
static void select_bus(int side){clk=9+2*side;dat=clk+1;err=0;}
static int poll(int reg,int mask){
    uint32_t t=ms;
    while(!err&&ms-t<150)if(rd(reg)&mask)return !err;
    return 0;
}
int tof_init(int side){
    static const uint8_t tune[]={
#include "tuning.inc"
    };
    select_bus(side);
    for(int i=clk;i<=dat;i++){
        GPIOA->OTYPER|=1u<<i;
        out(0,i,1);pin(0,i,1,0);
    }
    if(rd(0xc0)!=0xee||err)return 0;
    wr(0x88,0);wr(0x80,1);wr(255,1);wr(0,0);
    int saved=rd(0x91);
    wr(0,1);wr(255,0);wr(0x80,0);
    wr(0x60,rd(0x60)|0x12);wr(0x44,0);wr(0x45,32);wr(1,255);
    /* 读取出厂 SPAD 数量与有效位图 */
    wr(128,1);wr(255,1);wr(0,0);wr(255,6);wr(131,rd(131)|4);
    wr(255,7);wr(129,1);wr(128,1);wr(148,107);wr(131,0);
    if(!poll(131,255))return 0;
    wr(131,1);int info=rd(146);
    wr(129,0);wr(255,6);wr(131,rd(131)&~4);
    wr(255,1);wr(0,1);wr(255,0);wr(128,0);
    int map[6],count=0;
    for(int i=0;i<6;i++)map[i]=rd(176+i);
    wr(255,1);wr(79,0);wr(78,44);wr(255,0);wr(182,180);
    for(int i=0;i<48;i++){
        int m=1<<(i%8);
        if(((info&128)&&i<12)||count>=(info&127))map[i/8]&=~m;
        else if(map[i/8]&m)count++;
    }
    for(int i=0;i<6;i++)wr(176+i,map[i]);
    for(unsigned i=0;i<sizeof tune;i+=2)wr(tune[i],tune[i+1]);
    wr(10,4);wr(132,rd(132)&~16);wr(11,1);
    /* VHV、相位校准，启动连续测距 */
    for(int i=1;i<=2;i++){
        wr(1,i);wr(0,i==1?65:1);
        if(!poll(19,7))return 0;
        wr(11,1);wr(0,0);
    }
    wr(1,232);wr(128,1);wr(255,1);wr(0,0);wr(145,saved);
    wr(0,1);wr(255,0);wr(128,0);wr(0,2);
    return !err;
}
/* 0 等待新样本，负值表示总线异常或无效回波。 */
int range_mm(int side){
    select_bus(side);
    if(!(rd(19)&7))return err?-1:0;
    int code=(rd(20)>>3)&15;
    int mm=rd(30)*256;
    mm+=rd(31);wr(11,1);
    if(err)return -1;
    return code==11&&mm>0&&mm<2000?mm:-100-code;
}
