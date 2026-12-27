#ifndef __SCREEN_DRIVER_H
#define __SCREEN_DRIVER_H

#include"basic_function.h"

void Driver_Init(void);
uint8_t Unsigned_to_String(uint16_t num, char* str);
uint8_t Frac_to_String(uint32_t num,char *str,uint8_t width);
uint8_t Float_to_String(float value,char *str,uint8_t decimal_places);
u16 str_to_int(u8 *str,u8 len);
#endif
