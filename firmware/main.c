#include"basic_function.h"
#include <DSPLib.h>
#include"adc.h"
#include"screen_driver.h"

/**************** 常量声明区 ***************/
#define SAMPLE_BUFFER_SIZE      2048        //采样缓冲区大小
#define SAMPLES                 2048        // FFT点数
#define OFFSET                  2048        //直流偏置
#define VOLTAGE_SCALE_K         7.629395e-5 //FFT电压缩放系数
#define FREQUENCY_GATE          614400UL    // 0.25s
#define LOW_SAMPLE_BEGIN        0XCF        //低速采样指令
#define HIGH_SAMPLE_BEGIN       0XFC        //高速采样指令
#define MEASURE_END             0XEE        //停止采样指令
#define UART_SEND_BUF_SIZE      32          // 串口发送缓冲区大小
#define FLOAT_STR_BUF_SIZE      16          // 浮点数字符串缓存
#define FRAME_END_FLAG          0xFF        // 帧结束标志
#define TARGET_POINTS           730         // 固定发送750个点
#define UNIT_MV                 0XCD        // 单位显示为mV
#define UNIT_DBV                0XDC        // 单位显示为dBV

// 命令前缀常量
const char *PREFIX_SPECT1  = "low.pk";
const char *PREFIX_SPECT2  = "low.sf";
const char *PREFIX_SPECT3  = "high.pk";
const char *PREFIX_SPECT4  = "high.sf";

/**************** 变量声明区 ***************/
// === 20.48kHz采样的ADC缓冲区 ===//
#pragma DATA_SECTION(s_sample_buf1,"my_data")
static int16_t s_sample_buf1[SAMPLE_BUFFER_SIZE];
static uint16_t s_sample_index1 = 0;
static uint8_t low_speed_sample_flag = 0;

// === 2.048MHz采样的ADC缓冲区 ===//
#pragma DATA_SECTION(s_sample_buf2,"my_data")
static int16_t s_sample_buf2[SAMPLE_BUFFER_SIZE];
static uint8_t sample_done_flag = 0;
static uint8_t sample_start_flag = 0;
static uint8_t high_speed_sample_flag = 0;
static uint8_t ETS_flag = 0;

// === 等精度测频法校正SMCLK ===//
volatile static uint32_t signal_edge_cnt = 0;    //输入信号的边沿计数
volatile static uint32_t over_flow_cnt = 0;      //计数器回绕计数
volatile static uint32_t t0 = 0;                 //开始的时间戳
volatile static uint32_t tM = 0;                 //结束的时间戳
typedef enum {
    ST_IDLE,
    ST_RUNNING_BEGIN,
    ST_RUNNING,
    ST_CLOSING
}M_State;
M_State measure_state = ST_IDLE; //测频状态机
static uint8_t meas_freq_end_flag = 0;
static uint8_t freq_correct_flag = 0;

// ========== 计算偏差 ===========//
static float R_meas = 0;
volatile static int32_t ccr0_offset = 0;
static int32_t acc = 0;
static int16_t base = 383;

// === 20.48kHzADC的FFT结果缓冲区 ===//
static msp_fft_q15_params fftParams;
#pragma DATA_SECTION(fft_mag_buf,"my_data")
static float fft_mag_buf[SAMPLES/2];
static uint8_t fft_finished_flag = 0;
static float peak_mv = 0;
static float sfdr = 0;
#pragma DATA_SECTION(mag_lin,"my_data")
static float mag_lin[SAMPLES/2];   // 线性幅值，先算一次

// ======== MCU数据发送/接收 屏幕 ========== //
volatile static uint8_t receiveByte = 0;
static uint8_t trans_data_flag = 0;
static char uart_tx_buf[UART_SEND_BUF_SIZE];
static volatile const char *tx_ptr = NULL;
static volatile uint16_t tx_len = 0;
static volatile uint16_t tx_pos = 0;
static volatile uint8_t  tx_busy = 0;
static volatile uint8_t trans_data_end_flag = 0;
static uint8_t high_sample_flag = 0;
static uint8_t low_sample_flag = 0;
static volatile uint8_t measure_end_flag = 0;
static uint8_t transdata_low_flag = 0;
static uint8_t transdata_high_flag = 0;
static uint8_t unit_mv_flag = 1;
static uint8_t unit_dbv_flag = 0;

/*************** 函数声明区 *****************/
void FFT_Init(void);
void FFT_Calculate(_q15 *fftbuf);
void FFT_TransToMag(_q15 *fftbuf,float *fft_mag_buf);
uint32_t Expand_TimerTamp(uint16_t ccr);
void Send_BytesData(const char *str, uint16_t len);
void Send_Spectrum_Data(float value,const char*PREFIX_SPECT);
uint16_t SafeStrCat(char *dest, uint16_t dest_size, const char *src);
void Send_Spectrum_Wave(float *buffer);
uint8_t dbv10_to_wave(int16_t dbv10);
void Accu_Remove_DC(int16_t *sample_buffer);
void FFT_Analyze(_q15 *fftbuf,float *fft_mag_buf,float *peak_voltage,float *sfdr_db);   

void main(void)
{
    WDTCTL=WDTHOLD|WDTPW;   //关闭看门狗
    GPIO_Init();
    Clock_SwitchToXT1_24p576MHz();
    ADC_Init();
    TimerB1_Init();
    FFT_Init();
    eCOMP_Init();
    TimerB2_Init();
    Driver_Init();
    uint16_t p, r;
    PM5CTL0 &= ~LOCKLPM5;   //解锁GPIO
    __bis_SR_register(GIE);
    while(1)
    {
        /********* 采样模式判断 *************/
        if(receiveByte == LOW_SAMPLE_BEGIN)
        {
            transdata_low_flag = 1;
            transdata_high_flag = 0;
            low_speed_sample_flag = 1;
            high_speed_sample_flag = 0;
            receiveByte =0X00;
        }else if(receiveByte == HIGH_SAMPLE_BEGIN)
        {
            transdata_high_flag = 1;
            transdata_low_flag = 0;
            high_speed_sample_flag = 1;
            low_speed_sample_flag = 0;
            receiveByte =0X00;
        }else if(receiveByte == UNIT_MV){
            unit_mv_flag = 1;
            unit_dbv_flag = 0;
        }
        else if(receiveByte == UNIT_DBV){
            unit_dbv_flag = 1;
            unit_mv_flag = 0;
        }else if(receiveByte ==MEASURE_END)
        {
            measure_end_flag = 1;
            receiveByte =0X00;
        }

        if(measure_end_flag)
        {
            // === 停止一切采样 ===
            transdata_high_flag = 0;
            transdata_low_flag = 0;
            measure_end_flag = 0;
            low_sample_flag = 0;
            high_sample_flag = 0;
            low_speed_sample_flag = 0;
            high_speed_sample_flag = 0;
        }

        /********* 低速采样模式 *************/
        if(low_speed_sample_flag &&(!high_speed_sample_flag))
        {
            low_sample_flag = 1;
            high_sample_flag = 0;
            low_speed_sample_flag = 0;
            TB1CCR0=1199;
            TB1CCR1=199;
            TB2CCTL1&=~CCIE;    //关闭测频捕获
            TB2CTL&=~TBIE;
            sample_start_flag = 1;
        }
        /************** 高速采样模式 *************/
        if(high_speed_sample_flag &&(!low_speed_sample_flag))
        {
            high_sample_flag = 1;
            low_sample_flag = 0;
            high_speed_sample_flag = 0;
            TB1CCR0=383;
            TB1CCR1=6;
            freq_correct_flag = 1;
        }
        if (freq_correct_flag) {
            freq_correct_flag = 0;          
            signal_edge_cnt = 0;
            over_flow_cnt= 0;
            measure_state= ST_IDLE;
            TB2CCTL1&=~(CCIFG | COV);
            TB2CCTL1|=CCIE;
            TB2CTL&= ~TBIFG;
            TB2CTL|=TBIE;
        }
        if (meas_freq_end_flag) {
            meas_freq_end_flag = 0;
            uint32_t total_mclk = tM - t0;
            uint32_t M = signal_edge_cnt;
            if (M >= 4 && total_mclk > 0 && total_mclk < 0x80000000UL) {
                R_meas = (float)total_mclk / M;
                int k  = lround(24576.0 / R_meas);
                if (k >= 1) {
                    float frac = (float)k * R_meas / 64.0 - 384.0;
                    if (frac >  8.0) frac =  8.0;     // 限幅，防 ccr0_offset 溢出 int32
                    if (frac < -8.0) frac = -8.0;
                    ccr0_offset = (int32_t)(frac * (1L << 24));
                    sample_start_flag = 1;
                    acc=0;
                    ETS_flag = 1;
                }
            }
        }
        /****************************************/

        if(sample_start_flag)
        {
            ADCCTL0|=ADCENC;
            sample_start_flag = 0;
        }

        if(sample_done_flag)
        {
            sample_done_flag = 0;
            Accu_Remove_DC(s_sample_buf1);
            if(ETS_flag)
            {
                ETS_flag = 0;
                TB1CCR0=383;
                TB1CCR1 = 6;
                // === 2.048MHz的高速采样 === //
                for(p = 0; p < 32; p++)
                {
                    for(r = 0; r < 64; r++)
                    {
                        s_sample_buf2[32*r+p] = s_sample_buf1[64*p + r];
                    }
                }
            }else{
                memcpy((void*)s_sample_buf2, (void*)s_sample_buf1, SAMPLES * sizeof(int16_t));
                TB1CCR0=1199;
                TB1CCR1=199;
            }

            FFT_Calculate(s_sample_buf2);
            FFT_Analyze(s_sample_buf2, fft_mag_buf, &peak_mv, &sfdr);
            fft_finished_flag = 1;      
        }

        if(fft_finished_flag)
        {
            fft_finished_flag = 0; 
            trans_data_flag = 1;
        }

        if(trans_data_flag)
        {
            trans_data_flag = 0;
            Send_Spectrum_Wave(fft_mag_buf);
            if(transdata_low_flag)
            {
                Send_Spectrum_Data(peak_mv,PREFIX_SPECT1);
                Send_Spectrum_Data(sfdr,PREFIX_SPECT2);
            }else if(transdata_high_flag){
                Send_Spectrum_Data(peak_mv,PREFIX_SPECT3);
                Send_Spectrum_Data(sfdr,PREFIX_SPECT4);
            }
            trans_data_end_flag = 1;
        }

        if(trans_data_end_flag)
        {
            trans_data_end_flag = 0;
            if(low_sample_flag&&(!high_sample_flag))
            {
                low_sample_flag = 0;
                low_speed_sample_flag = 1;
                high_speed_sample_flag = 0;
            }
            if(high_sample_flag&&(!low_sample_flag))
            {
                high_sample_flag = 0;
                high_speed_sample_flag = 1;
                low_speed_sample_flag = 0;
            }

        }
    }
}

/*********** 中断 ************/
#pragma vector=ADC_VECTOR
__interrupt void ADC_ISR(void)
{
    switch(ADCIV)
    {
        case ADCIV__ADCIFG0:
            s_sample_buf1[s_sample_index1++] = (int16_t)(((int16_t)ADCMEM0 - OFFSET) << 4);       //去直流偏置，并转换为Q15格式
            if(ETS_flag)
            {
                TB1CCR1 = 12 * (s_sample_index1 >> 6) + 6;   // index/64 → 相位号;每相位+12
                acc += ccr0_offset;
                if(acc >= (1L<<24))
                {
                    acc -=(1L<<24);
                    TB1CCR0 = base + 1;
                }
                else if (acc <= -(1L<<24))
                {
                    acc += (1L<<24);
                    TB1CCR0 = base - 1; 
                }else{
                    TB1CCR0 = base; 
                } 
            }

            if(s_sample_index1>=SAMPLE_BUFFER_SIZE)
            {
                s_sample_index1 = 0;
                sample_done_flag = 1;
                ADCCTL0&=~ADCENC; 
            }
        break;
        default:    break;
    }
}

#pragma vector = TIMER2_B1_VECTOR
__interrupt void Timer2_ISR(void)
{
    switch(__even_in_range(TB2IV, TBIV__TBIFG))
    {
    case TBIV__TBCCR1:
    {
        uint16_t ccr_value = TB2CCR1;          

        if (TB2CCTL1 & COV) {                  
            TB2CCTL1 &= ~COV;
            if (measure_state == ST_RUNNING || measure_state == ST_CLOSING) {
                measure_state = ST_IDLE;        
                break;
            }
        }

        uint32_t t = Expand_TimerTamp(ccr_value);

        switch(measure_state)
        {
            case ST_IDLE:
                measure_state = ST_RUNNING_BEGIN;   // 启动同步
                over_flow_cnt = 0;
            break;
            case ST_RUNNING_BEGIN:
                t0 = t;  signal_edge_cnt = 0;
                measure_state = ST_RUNNING;
            break;
            case ST_RUNNING:
                signal_edge_cnt++;
                if ((t - t0) >= FREQUENCY_GATE) measure_state = ST_CLOSING;
            break;
            case ST_CLOSING:
                signal_edge_cnt++;
                tM = t;
                TB2CCTL1 &= ~CCIE;
                TB2CTL   &= ~TBIE;
                measure_state = ST_IDLE;
                meas_freq_end_flag = 1;
            break;
            default: break;
        }
        break;
    }
    case TBIV__TBIFG:
        over_flow_cnt++;
    break;
    default: break;
    }
}

// ======== UART中断 =========
#pragma vector=USCI_A0_VECTOR
__interrupt void USCI_A0_ISR(void)
{
    switch (__even_in_range(UCA0IV, USCI_UART_UCTXCPTIFG)) {
    case USCI_NONE: break;
    case USCI_UART_UCRXIFG:
        receiveByte = UCA0RXBUF;
        __no_operation();
    break;
    case USCI_UART_UCTXIFG: 
    break;
    case USCI_UART_UCSTTIFG: break;
    case USCI_UART_UCTXCPTIFG: break;
    default: break;
    }
}

/***************************************************/
// === 精确去直流分量 ===
void Accu_Remove_DC(int16_t *sample_buffer)
{
    int32_t sum = 0;
    uint16_t i = 0;
    for (i = 0; i < SAMPLES; i++) sum += sample_buffer[i];
    int32_t mean = (sum >= 0) ? (sum + SAMPLES/2) / SAMPLES
                              : (sum - SAMPLES/2) / SAMPLES;

    for (i = 0; i < SAMPLES; i++)
        sample_buffer[i]-=(int16_t)mean;
}

void FFT_Init(void)
{
    /* 配置FFT参数 */
    fftParams.length       = SAMPLES;
    fftParams.bitReverse   = true;
    fftParams.twiddleTable = MAP_msp_cmplx_twiddle_table_2048_q15;
}

void FFT_Calculate(_q15 *fftbuf)
{
    MAP_msp_fft_fixed_q15(&fftParams, fftbuf);
}

void FFT_TransToMag(_q15 *fftbuf,float *fft_mag_buf)
{
    uint16_t k=0;
    for(k=0;k<SAMPLES/2;k++)
    {
        int16_t re = fftbuf[2*k];
        int16_t img = fftbuf[2*k+1];
        // === V ===
        if(unit_mv_flag)
        {
            fft_mag_buf[k]=(float)sqrtf((float)re*re+(float)img*img)*VOLTAGE_SCALE_K;   //峰值电压
        }
        // === dBFS ===
        if(unit_dbv_flag)
        {
            float M=(float)sqrtf((float)re*re+(float)img*img);
            if(M<1.0f)  M=1.0f;
            fft_mag_buf[k] = 20.0f*log10f(M/16384.0f); 
        }
        // === dB ===
        // float mag = (float)sqrtf((float)re*re+(float)img*img);
        // if(mag < 1.0f) mag = 1.0f;              // 防 log(0)
        // fft_mag_buf[k] = 20.0f*log10f(mag);      // dB（参考点随意，SFDR是差值，不影响）
    }
}

// 输出：填充显示缓冲 + 算出峰值电压(mV)与SFDR(dB)
// 显示用(mV 或 dBV)
// 输出：峰值电压 mV
// 输出：SFDR dB
void FFT_Analyze(_q15 *fftbuf,float *fft_mag_buf,float *peak_voltage,float *sfdr_db)        
{
    const uint16_t DC_SKIP=1;   // 跳过直流附近 bin
    const int      GUARD=10;   // 基波两侧屏蔽的泄漏 bin 数
    uint16_t k = 0;
    /* 1) 线性幅值，只算一次 */
    for (k = 0; k < SAMPLES / 2; k++)
    {
        float re = (float)fftbuf[2*k];
        float im = (float)fftbuf[2*k + 1];
        mag_lin[k] = sqrtf(re*re + im*im);
        if(mag_lin[k]<0.01)   mag_lin[k] = 0.0f;
    }

    /* 2) 找基波(最大峰)，跳过直流 */
    uint16_t fund_k = DC_SKIP;
    float    fund_m = 0.0f;
    for (k = DC_SKIP; k < SAMPLES / 2; k++)
        if (mag_lin[k] > fund_m) { fund_m = mag_lin[k]; fund_k = k; }

    /* 3) 找最大杂散(第二大峰)，排除基波±GUARD 和直流 */
    int lo = (int)fund_k - GUARD;
    int hi = (int)fund_k + GUARD;
    float spur_m = 0.0f;
    for (k = DC_SKIP; k < SAMPLES / 2; k++)
    {
        if ((int)k >= lo && (int)k <= hi) continue;   // 跳过基波及泄漏
        if (mag_lin[k] > spur_m) spur_m = mag_lin[k];
    }

    /* 4) 峰值电压(mV) 与 SFDR(dB) */
    *peak_voltage = fund_m * VOLTAGE_SCALE_K*1000;
    if (spur_m < 1.0f) spur_m = 1.0f;                 // 防 log(0)
    *sfdr_db = 20.0f * log10f(fund_m / spur_m);       // 基波与最大杂散之比

    /* 5) 按当前单位填显示缓冲 */
    for (k = 0; k < SAMPLES / 2; k++)
    {
        if (unit_mv_flag)
            fft_mag_buf[k] = mag_lin[k] * VOLTAGE_SCALE_K;
        else /* dBV */
        {
            float M = (mag_lin[k] < 1.0f) ? 1.0f : mag_lin[k];
            fft_mag_buf[k] = 20.0f * log10f(M / 16384.0f);
        }
    }
}

uint32_t Expand_TimerTamp(uint16_t ccr)
{
    uint32_t ovf=over_flow_cnt;
    if((TB2CTL & TBIFG) && (ccr<0X8000u))   ovf++;
    return (ovf<<16)|ccr;
}

// ===== 串口发送 =========
void Send_BytesData(const char *str, uint16_t len)
{
    if (len == 0 || str == NULL || tx_busy) return;

    tx_ptr = str;
    tx_len = len;
    tx_pos = 0;
    tx_busy = 1;

    UCA0TXBUF = tx_ptr[tx_pos++];
    UCA0IE |= UCTXIE;
}
// ===== 发送频谱数据 ======
void Send_Spectrum_Data(float value,const char*PREFIX_SPECT)
{
    uint8_t i = 0;
    char result[FLOAT_STR_BUF_SIZE];
    Float_to_String(value, result, 0);

    uint16_t pos = 0;
    pos += SafeStrCat(uart_tx_buf + pos, UART_SEND_BUF_SIZE - pos, PREFIX_SPECT);
    pos += SafeStrCat(uart_tx_buf + pos, UART_SEND_BUF_SIZE - pos, ".val=");
    pos += SafeStrCat(uart_tx_buf + pos, UART_SEND_BUF_SIZE - pos, result);

    uart_tx_buf[pos++] = FRAME_END_FLAG;
    uart_tx_buf[pos++] = FRAME_END_FLAG;
    uart_tx_buf[pos++] = FRAME_END_FLAG;

    for (i = 0; i < pos; i++) 
    {
        while (!(UCA0IFG & UCTXIFG));
        UCA0TXBUF = uart_tx_buf[i];
    }

    // Send_BytesData(uart_tx_buf, pos);
}

void Send_Spectrum_Wave(float *buffer)
{
    uint16_t i;                                                                 
    uint16_t header_len = 0;
    float temp_value;
    const char *header_template;
    // 发送指令头 addt a.id,0,xxx
    if(transdata_low_flag )
    {
        header_template = "addt a.id,0,730";
    }
    if(transdata_high_flag)
    {
        header_template = "addt b.id,0,730";
    }
    for (i = 0; header_template[i] != '\0'; i++) {
        uart_tx_buf[header_len++] = header_template[i];
    }

    for (i = 0; i < header_len; i++) 
    {
        while (!(UCA0IFG & UCTXIFG));
        UCA0TXBUF = uart_tx_buf[i];
    }

    // 发送结束符 0xFF
    for (i = 0; i < 3; i++) {
        while (!(UCA0IFG & UCTXIFG));
        UCA0TXBUF = 0xFF;
    }    
    __delay_cycles(245760);

    while (!(UCA0IFG & UCTXIFG));
    UCA0TXBUF = 0x00;
    while (!(UCA0IFG & UCTXIFG));
    UCA0TXBUF = 0x00;
    
    if(unit_mv_flag)
    {
        for (i = 0; i < TARGET_POINTS; i++) {
            temp_value = buffer[i]*255.0f;
            if (temp_value> 255.0f) temp_value = 255.0f;        /* 超量程削顶（台式仪器的做法） */
            else if (temp_value<=0.0f) temp_value = 0.0f;
            while(!(UCA0IFG&UCTXIFG));
            UCA0TXBUF = (uint8_t)temp_value;
        }
    }
    if(unit_dbv_flag)
    {
        for (i = 0; i < TARGET_POINTS; i++) {
            temp_value = dbv10_to_wave((int16_t)buffer[i]*10);
            while(!(UCA0IFG&UCTXIFG));
            UCA0TXBUF = (uint8_t)temp_value;
        }
    }
    __delay_cycles(12288000);
}

// 定点 dBV，单位 0.1 dBV（例如 -623 表示 -62.3 dBV）
// 显示区间：-80 dBV（底=0） ~ 0 dBV（顶=255）
uint8_t dbv10_to_wave(int16_t dbv10)   // dbv10 = dBV * 10
{
    if (dbv10 > 0)    dbv10 = 0;       // 上限钳到 0 dBV
    if (dbv10 < -800) dbv10 = -800;    // 下限钳到 -80 dBV
    // (dbv10 + 800) 范围 0..800  →  *255/800
    return (uint8_t)(((int32_t)(dbv10 + 800) * 255+400) / 800);
}

// 安全字符串拼接（防越界）
uint16_t SafeStrCat(char *dest, uint16_t dest_size, const char *src)
{
    if (dest_size == 0 || dest == NULL || src == NULL) return 0;
    uint16_t len = strlen(src);
    if (len >= dest_size) len = dest_size - 1;
    memcpy(dest, src, len);
    return len;
}

