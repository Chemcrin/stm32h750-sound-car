#pragma once
#include <stdint.h>
#define FFT_SIZE 256
#define FS (32000000.f/31/64)
#define RADIUS_MM 54.f
#define OFFSET_DEG 0.f
/* DAT1 L/R 至 DAT6 L/R 在圆周上的位置，车头为0，向右递增 */
#define SLOTS {0,1,2,3,4,5,6,7,8,9,10,11}
#define POLARITY {1,1,1,1}
#define MIN_RMS 12
#define STOP_MM 300
#define CLEAR_MM 400
typedef struct {int angle,quality,rms[12],valid;} Bearing;
extern int16_t audio[12][FFT_SIZE];
void prepare(void);
Bearing locate(void);
int decide(Bearing b,int front,int rear,int mode,int *left,int *right);
extern volatile uint32_t ms;
void pin(int port,int n,int mode,int af);
void out(int port,int n,int high);
int tof_init(int side);
int range_mm(int side);
void capture_init(void);
int frame(void);
void motor_init(void);
void drive(int l,int r);
