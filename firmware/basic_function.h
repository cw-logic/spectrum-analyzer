#ifndef __BASIC_FUNCTION_H
#define __BASIC_FUNCTION_H

#include <msp430fr2355.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>   
#include <time.h>     
#include <math.h>

#define u8 unsigned char
#define u16 unsigned int
#define u32 unsigned long
#define u64 unsigned long long

void Delay_us(u32 us);
void Delay_ms(u16 ms);
void Delay_s (u16 s);

void GPIO_Init(void);
void Dco_Config_1MHz(void);                 //DCO频率配置为1MHZ
void Dco_Config_2MHz(void);                 //DCO频率配置为2MHZ
void Dco_Config_4MHz(void);                 //DCO频率配置为4MHZ
void Dco_Config_8MHz(void);                 //DCO频率配置为8MHZ
void Dco_Config_16MHz(void);                //DCO频率配置为16MHZ
void Dco_Config_24MHz(void);  
void Software_Trim(u8 MCLK_FREQ_MHZ);       //软件校准时钟频率函数
void Clock_SwitchToXT1_24p576MHz(void);         //时钟来源为外接无源晶振

#endif
