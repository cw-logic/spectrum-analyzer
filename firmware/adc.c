#include "adc.h"

/*============================================================================
 *  [RECONSTRUCTED FILE — 请核对引脚]
 *  原项目归档目录中只有 adc.h 声明，缺少 adc.c 的定义文件；本文件依据
 *  main.c 的调用方式与同作者 MSP430FR2355 工程模板（adc12.c）还原：
 *    - ADC12_B：12 位，SMCLK 分频 ADC 时钟，Timer_B1.1 硬件触发
 *    - TB1：SMCLK，UP 模式，OUTMOD_3 置位/复位输出（默认低速档 20.48 ksps）
 *    - eCOMP1：比较器，将输入信号整形为 LVTTL 供 TB2 捕获
 *    - TB2：SMCLK 连续计数 + CCR1 上升沿捕获（等精度测频的时间基）
 *  注意：ADC 输入通道此处设为 A2 (P1.2)，请按实际 PCB 接线核对
 *  （如接 P1.0 则改为 ADCINCH_0 + BIT0，接 P1.1 则 ADCINCH_1 + BIT1）。
 *==========================================================================*/

/*===============  ADC 初始化配置  ===============*/
void ADC_Init(void)
{
    ADCCTL0 &= ~(ADCON | ADCENC);
    ADCCTL0 |= ADCMSC_0 | ADCSHT_1;      /* 单次采样 | 8 个 ADCCLK 采样保持时间 */
    ADCCTL1 |= ADCCONSEQ_2 | ADCSSEL_3 | ADCDIV_3 | ADCSHP_1 | ADCSHS_2;
                                         /* 单通道重复 | SMCLK | 4 分频 | 定时器触发(TB1.1) */
    ADCCTL2  = ADCRES_2 | ADCDF_0;       /* 12 位 ADC | 无符号二进制 */
    ADCMCTL0 |= ADCINCH_2;               /* 模拟输入 A2 = P1.2（按实际接线修改） */
    P1SEL0 |= BIT2;
    P1SEL1 |= BIT2;
    PMMCTL0_H = PMMPW_H;                 /* 解锁 PMM 寄存器 */
    PMMCTL2 |= INTREFEN | REFVSEL_2;     /* 内部 2.5 V 基准 */
    ADCMCTL0 |= ADCSREF_1;
    ADCIFG &= ~ADCIFG0;
    ADCIE |= ADCIE0;                     /* 使能转换完成中断 */
    __delay_cycles(400);                 /* 等待基准建立 */
    ADCCTL0 |= ADCON;
    __delay_cycles(5000);
}

/*===============  Timer_B1：触发 ADC 采样  ===============*/
void TimerB1_Init(void)
{
    TB1CTL = TBSSEL__SMCLK | TBCLR | MC__UP;
    TB1CCR0 = 1199;                      /* 24.576 MHz / 1200 = 20.48 kHz（默认低速档） */
    TB1CCR1 = 199;
    TB1CCTL1 = CLLD_1 | OUTMOD_3;        /* 置位/复位：CCR1 置位、CCR0 复位，输出触发 ADC */
}

/*===============  eCOMP1：输入信号整形为 LVTTL  ===============*/
void eCOMP_Init(void)
{
    CP1CTL0 |= CPNSEL_1 | CPPSEL_0;
    CP1CTL0 |= CPNEN_1 | CPPEN_1;
    /* V+ > V- 输出高 | 低功耗模式 | 使能比较器 | 迟滞 30 mV */
    CP1CTL1 |= CPINV_0 | CPMSEL_0 | CPEN_1 | CPHSEL_3;
    /* V+ --> P2.5 , V- --> P2.4 */
    P2SEL0 |= BIT4 | BIT5;
    P2SEL1 |= BIT4 | BIT5;
}

/*===============  Timer_B2：等精度测频输入捕获  ===============*/
void TimerB2_Init(void)
{
    TB2CTL   = TBSSEL__SMCLK | MC__CONTINUOUS | TBCLR; /* SMCLK 连续计数：32 位时间基（溢出计数扩展） */
    TB2CCTL1 = CAP_1 | SCS_1 | CM_1 | CCIS_1;          /* 上升沿捕获 CCI1B（eCOMP1 输出内部路由） */
    TB2CCTL1 &= ~(CCIFG | COV);                        /* 清残留捕获标志 / 溢出标志 */
    /* CCIE 与 TBIE 由 main.c 在启动测频时打开 */
}
