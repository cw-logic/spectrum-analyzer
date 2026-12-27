#include"screen_driver.h"
#include <math.h>

void Driver_Init(void)
{
    P1SEL0 |= BIT6 | BIT7;                    // set 2-UART pin as second function
    // Configure UART
    UCA0CTLW0 |= UCSWRST;
    UCA0CTLW0 |= UCSSEL__SMCLK;

    // 波特率配置: SMCLK=24.576MHz, Baud=38400, 使用OS16
    // BR = 24576000 / (38400 * 16) = 40
    UCA0BR0 = 0x28;  // 40 的低字节
    UCA0BR1 = 0x00;  // 40 的高字节
    UCA0MCTLW = 0x0000 | UCOS16; // OS16使能，UCBRF和UCBRS为0

    UCA0CTLW0 &= ~UCSWRST;                    // Initialize eUSCI
    UCA0IE |= UCRXIE;                         // Enable USCI_A0 RX
}

// 辅助函数：无符号整数转字符串
uint8_t Unsigned_to_String(uint16_t num, char* str)
{
    char temp[8];
    uint8_t i = 0, j = 0;

    if(num == 0)
    {
        str[j++] = '0';
        return 1;
    }

    while(num > 0)
    {
        temp[i++] = num % 10 + '0';
        num /= 10;
    }

    while(i > 0)
    {
        str[j++] = temp[--i];
    }
    str[j] = '\0';
    return j;
}

uint8_t Frac_to_String(uint32_t frac, char* str, uint8_t decimals)
{
    char temp[10];
    uint8_t len = 0;
    int8_t i;

    for(i = 0; i < decimals; i++)
    {
        temp[i] = 0;
    }

    i = decimals - 1;
    while(frac > 0 && i >= 0)
    {
        temp[i--] = frac % 10 + '0';
        frac /= 10;
    }

    for(i = 0; i < decimals; i++)
    {
        str[len++] = (temp[i] == 0) ? '0' : temp[i];
    }

    return len;
}

uint8_t Float_to_String(float value, char* str, uint8_t decimal_places)
{
    uint8_t len = 0;
    uint32_t int_part = 0;
    uint32_t frac_part = 0;
    uint32_t multiplier = 1;
    uint8_t i;

    str[0] = '\0';

    // ========== 1. 处理符号（修复：防止极小负数爆炸） ==========
    if (value < 0.0f)
    {
        str[len++] = '-';
        value = fabsf(value); // 必须用 fabsf，绝对安全
    }

    // ========== 2. 计算倍率 ==========
    for (i = 0; i < decimal_places; i++)
    {
        multiplier *= 10;
    }

    // ========== 3. 整数+小数分离（修复：四舍五入+防溢出） ==========
    float total = value * multiplier + 0.5f;  // 整体四舍五入
    int_part = (uint32_t)(total / multiplier);
    frac_part = (uint32_t)(total - (float)int_part * multiplier);

    // ========== 4. 整数部分 ==========
    len += Unsigned_to_String(int_part, &str[len]);

    // ========== 5. 小数点 ==========
    if (decimal_places > 0)
    {
        str[len++] = '.';
    }

    // ========== 6. 小数部分 ==========
    if (decimal_places > 0)
    {
        len += Frac_to_String(frac_part, &str[len], decimal_places);
    }

    // ========== 7. 必须加结束符（修复：核心！） ==========
    str[len] = '\0';

    return len;
}

u16 str_to_int(u8 *str,u8 len)
{
    u16 result=0;
    u8 i=0;
    for(i=0;i<len;i++)
    {
        if(str[i]>='0' && str[i]<='9')
        {
            result=result*10+(str[i]-'0');
        }
        else {
            break;
        }
    }
    return result;
}
