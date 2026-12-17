#include "board.h"
#include <math.h>
#include <stdio.h>
#include <assert.h>
int main(void){
    prepare();
    assert(!locate().valid);
    int l,r;
    for(int a=-180;a<180;a+=10){
        for(int m=0;m<12;m++)for(int i=0;i<FFT_SIZE;i++){
            double t=i/FS+.054/343*cos((a-30*m)*.01745329252);
            audio[m][i]=1200*(sin(6283*t)+sin(14890*t)+sin(29618*t));
        }
        Bearing b=locate();
        assert(b.valid&&b.angle==a);
    }
    for(int i=0;i<FFT_SIZE;i++)audio[5][i]=0;
    assert(!locate().valid);
    Bearing b={.valid=1,.angle=60};
    for(int i=0;i<3;i++)decide(b,700,700,'t',&l,&r);
    assert(l>0&&r<0);
    assert(!decide(b,300,600,'f',&l,&r)&&!l&&!r);
    assert(!decide(b,350,600,'f',&l,&r));
    assert(decide(b,500,600,'f',&l,&r)&&l==16&&r==16);
    assert(!decide(b,700,-2,'b',&l,&r));
    assert(decide(b,700,700,'b',&l,&r)&&l<0&&r<0);
    assert(!decide(b,700,700,0,&l,&r));
    puts("PASS: 36 bearings, silence, missing channel, steering, stop, hysteresis, slow, timeout, reverse, idle");
}
