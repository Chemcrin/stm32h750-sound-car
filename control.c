#include "board.h"
#include <math.h>
#include <stdlib.h>
int16_t audio[12][FFT_SIZE];
static float cs[FFT_SIZE],sn[FFT_SIZE],window[FFT_SIZE],delay[36][12];
typedef struct {float x,y;} Complex;
static Complex spectrum[12][FFT_SIZE];
void prepare(void){
    const int slots[]=SLOTS;
    for(int i=0;i<FFT_SIZE;i++){
        float a=6.2831853f*i/FFT_SIZE;
        cs[i]=cosf(a); sn[i]=sinf(a);window[i]=.5f-.5f*cs[i];
    }
    for(int a=0;a<36;a++)for(int m=0;m<12;m++)
        delay[a][m]=RADIUS_MM*FS/343000.f*cosf((10*a-30*slots[m]-OFFSET_DEG)*.017453293f);
}
/* 去直流、加 Hann 窗、基二 FFT。保留各方向之间的相对能量。 */
static int transform(int m){
    Complex *v=spectrum[m];
    float mean=0,p=0;
    for(int i=0;i<FFT_SIZE;i++)mean+=audio[m][i];
    mean/=FFT_SIZE;
    for(int i=0,j=0;i<FFT_SIZE;i++){
        float s=audio[m][i]-mean;p+=s*s;
        v[j]=(Complex){s*window[i],0};
        int b=FFT_SIZE/2;
        while(b&&(j&b)){j^=b;b>>=1;}
        j|=b;
    }
    for(int h=1;h<FFT_SIZE;h*=2)for(int i=0;i<FFT_SIZE;i+=2*h)for(int k=0;k<h;k++){
        int t=k*FFT_SIZE/(2*h);
        Complex u=v[i+k],w=v[i+k+h];
        float x=cs[t]*w.x+sn[t]*w.y,y=cs[t]*w.y-sn[t]*w.x;
        v[i+k]=(Complex){u.x+x,u.y+y};
        v[i+k+h]=(Complex){u.x-x,u.y-y};
    }
    return (int)sqrtf(p/FFT_SIZE);
}
Bearing locate(void){
    Bearing b={0};
    int good=1;
    for(int m=0;m<12;m++){
        b.rms[m]=transform(m);
        if(b.rms[m]<MIN_RMS||b.rms[m]>22000)good=0;
    }
    if(!good)return b;
    /* 频域延时求和，按候选方位补偿提前到达的相位。 */
    float scores[36],peak=0,total=0;
    int best=0;
    for(int a=0;a<36;a++){
        float sum=0;
        for(int k=5;k<=94;k++){
            float x=0,y=0;
            for(int m=0;m<12;m++){
                Complex z=spectrum[m][k];
                int t=((int)(256.5f+k*delay[a][m]))&255;
                x+=z.x*cs[t]+z.y*sn[t];y+=z.y*cs[t]-z.x*sn[t];
                if(!a)total+=z.x*z.x+z.y*z.y;
            }
            sum+=x*x+y*y;
        }
        scores[a]=sum;
        if(sum>peak){peak=sum;best=a;}
    }
    float other=0;
    for(int i=0;i<36;i++){
        int d=abs(i-best);
        if(d>=4&&d<=32&&scores[i]>other)other=scores[i];
    }
    b.angle=(best>=18?best-36:best)*10;
    b.quality=(int)(100*(peak-other)/(peak+1));
    b.valid=b.quality>=12&&peak>4*total&&total>12.f*FFT_SIZE*FFT_SIZE*MIN_RMS*MIN_RMS*.05f;
    return b;
}
/* 模式 f/b 直行试验，t 追声。每次都重新审核两侧测距。 */
int decide(Bearing b,int front,int rear,int mode,int *left,int *right){
    static int blocked=1,stable,last;
    *left=*right=0;
    if(front<=STOP_MM||rear<=STOP_MM)blocked=1;
    else if(front>=CLEAR_MM&&rear>=CLEAR_MM)blocked=0;
    if(blocked||!mode){stable=0;return 0;}
    int distance=mode=='b'?rear:front;
    int speed=distance<550?16:24;
    if(mode=='f'||mode=='b'){
        *left=*right=mode=='b'?-speed:speed;return 1;
    }
    if(mode!='t'||!b.valid){stable=0;return 0;}
    int delta=abs(b.angle-last);
    if(delta>20&&delta<340)stable=0;
    last=b.angle;
    if(stable<3)stable++;
    if(stable<3)return 0;
    if(abs(last)<=10)*left=*right=speed;
    else{
        *left=last>0?20:-20;*right=-*left;
    }
    return 1;
}
