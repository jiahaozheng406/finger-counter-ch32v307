#include "bsp.h"
#include "airball_cdc.h"
#include <math.h>
static int16_t temperature_offset;
static float die_temperature=NAN;
static uint16_t temperature_raw,temperature_flags;
static uint32_t temperature_next,temperature_sum;
static uint8_t temperature_ready,temperature_busy,temperature_count;
static void temperature_init(void){
    ADC_InitTypeDef adc={0};unsigned i;int32_t sum=0;uint32_t start,factory=*(volatile uint32_t*)0x1FFFF720;
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_ADC1,ENABLE);RCC_ADCCLKConfig(RCC_PCLK2_Div8);ADC_DeInit(ADC1);
    adc.ADC_Mode=ADC_Mode_Independent;adc.ADC_ExternalTrigConv=ADC_ExternalTrigConv_None;
    adc.ADC_DataAlign=ADC_DataAlign_Right;adc.ADC_NbrOfChannel=1;ADC_Init(ADC1,&adc);ADC_Cmd(ADC1,ENABLE);ADC_BufferCmd(ADC1,DISABLE);
    /* Same ADC offset principle as the WCH example, with bounded startup waits. */
    for(i=0;i<10;i++){
        ADC_ResetCalibration(ADC1);start=ab_clock();
        while(ADC_GetResetCalibrationStatus(ADC1))if((uint32_t)(ab_clock()-start)>SystemCoreClock/100)return;
        ADC_StartCalibration(ADC1);start=ab_clock();
        while(ADC_GetCalibrationStatus(ADC1))if((uint32_t)(ab_clock()-start)>SystemCoreClock/100)return;
        sum+=ADC1->RDATAR;
    }
    temperature_offset=(int16_t)(2048-sum/10);ADC_BufferCmd(ADC1,ENABLE);ADC_TempSensorVrefintCmd(ENABLE);
    if((factory&65535)<600||(factory&65535)>1800||(factory>>16)>150)return;
    temperature_ready=1;
}
void bsp_temperature_poll(uint32_t now){
    if(!temperature_ready)return;
    if(temperature_busy){
        if(!ADC_GetFlagStatus(ADC1,ADC_FLAG_EOC)){
            if((uint32_t)(now-temperature_next)>100){temperature_busy=0;temperature_flags=0;temperature_next=now+1000;}
            return;
        }
        temperature_sum+=ADC_GetConversionValue(ADC1);temperature_count++;temperature_busy=0;
        if(temperature_count>=16){
            int32_t corrected=(int32_t)(temperature_sum/16)+temperature_offset;float value;
            temperature_raw=(uint16_t)(corrected<0?0:(corrected>4095?4095:corrected));
            value=(float)TempSensor_Volt_To_Temper(temperature_raw*3300/4096);
            if(temperature_raw&&temperature_raw<4095&&value>=-40&&value<=125){die_temperature=isfinite(die_temperature)?die_temperature*.85f+value*.15f:value;temperature_flags=1;}
            else temperature_flags=0;
            temperature_count=0;temperature_sum=0;temperature_next=now+1000;return;
        }
    }else if((int32_t)(now-temperature_next)<0)return;
    ADC_RegularChannelConfig(ADC1,ADC_Channel_TempSensor,1,ADC_SampleTime_239Cycles5);ADC_SoftwareStartConvCmd(ADC1,ENABLE);temperature_busy=1;
}
float bsp_temperature(void){return temperature_flags?die_temperature:NAN;}
uint16_t bsp_temperature_raw(void){return temperature_raw;}
uint16_t bsp_temperature_flags(void){return temperature_flags;}
static volatile uint32_t milliseconds;
static volatile uint8_t rx[512],tx[2048];
static volatile uint16_t rx_head,rx_tail,tx_head,tx_tail;
volatile uint32_t bsp_rx_overflow,bsp_tx_drop;
void TIM2_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void USART1_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void TIM2_IRQHandler(void){if(TIM_GetITStatus(TIM2,TIM_IT_Update)){TIM_ClearITPendingBit(TIM2,TIM_IT_Update);milliseconds++;}}
void USART1_IRQHandler(void){
    if(USART_GetITStatus(USART1,USART_IT_RXNE)){
        uint8_t b=(uint8_t)USART_ReceiveData(USART1);uint16_t next=(rx_head+1)&511;
        if(next==rx_tail)bsp_rx_overflow++;else {rx[rx_head]=b;rx_head=next;}
    }
    if(USART_GetITStatus(USART1,USART_IT_TXE)){
        if(tx_tail==tx_head)USART_ITConfig(USART1,USART_IT_TXE,DISABLE);
        else {USART_SendData(USART1,tx[tx_tail]);tx_tail=(tx_tail+1)&2047;}
    }
}
void bsp_init(void){
    GPIO_InitTypeDef gpio={0};USART_InitTypeDef uart={0};TIM_TimeBaseInitTypeDef timer={0};NVIC_InitTypeDef irq={0};RCC_ClocksTypeDef clocks;
    SystemCoreClockUpdate();NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    /* SDK startup enters user mode: use the memory-mapped free-running SysTick,
       never the machine-privileged mcycle CSR. USB delays share this clock. */
    SysTick->CTLR=0;SysTick->CNT=0;SysTick->CMP=~(uint64_t)0;SysTick->CTLR=5;
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA|RCC_APB2Periph_USART1,ENABLE);
    gpio.GPIO_Pin=GPIO_Pin_0;gpio.GPIO_Speed=GPIO_Speed_10MHz;gpio.GPIO_Mode=GPIO_Mode_Out_PP;GPIO_Init(GPIOA,&gpio);GPIO_SetBits(GPIOA,GPIO_Pin_0);
    gpio.GPIO_Pin=GPIO_Pin_2;gpio.GPIO_Mode=GPIO_Mode_IPU;GPIO_Init(GPIOA,&gpio);
    gpio.GPIO_Pin=GPIO_Pin_9;gpio.GPIO_Speed=GPIO_Speed_50MHz;gpio.GPIO_Mode=GPIO_Mode_AF_PP;GPIO_Init(GPIOA,&gpio);
    gpio.GPIO_Pin=GPIO_Pin_10;gpio.GPIO_Mode=GPIO_Mode_IN_FLOATING;GPIO_Init(GPIOA,&gpio);
    #ifdef AB_FINGER_COUNT
    uart.USART_BaudRate=460800;
#else
    uart.USART_BaudRate=115200;
#endif
    uart.USART_WordLength=USART_WordLength_8b;uart.USART_StopBits=USART_StopBits_1;
    uart.USART_Parity=USART_Parity_No;uart.USART_HardwareFlowControl=USART_HardwareFlowControl_None;uart.USART_Mode=USART_Mode_Rx|USART_Mode_Tx;
    USART_Init(USART1,&uart);USART_ITConfig(USART1,USART_IT_RXNE,ENABLE);USART_Cmd(USART1,ENABLE);
    irq.NVIC_IRQChannel=USART1_IRQn;irq.NVIC_IRQChannelPreemptionPriority=1;irq.NVIC_IRQChannelSubPriority=0;irq.NVIC_IRQChannelCmd=ENABLE;NVIC_Init(&irq);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2,ENABLE);RCC_GetClocksFreq(&clocks);
    timer.TIM_Prescaler=(uint16_t)((clocks.PCLK1_Frequency*(clocks.PCLK1_Frequency==clocks.HCLK_Frequency?1:2))/1000000-1);
    timer.TIM_Period=999;timer.TIM_CounterMode=TIM_CounterMode_Up;timer.TIM_ClockDivision=TIM_CKD_DIV1;
    TIM_TimeBaseInit(TIM2,&timer);TIM_ClearITPendingBit(TIM2,TIM_IT_Update);TIM_ITConfig(TIM2,TIM_IT_Update,ENABLE);
    irq.NVIC_IRQChannel=TIM2_IRQn;irq.NVIC_IRQChannelPreemptionPriority=0;NVIC_Init(&irq);TIM_Cmd(TIM2,ENABLE);
    ab_cdc_init();
    temperature_init();
}
uint32_t bsp_ms(void){return milliseconds;}
uint32_t ab_clock(void){return (uint32_t)SysTick->CNT;}
uint32_t ab_clock_hz(void){return SystemCoreClock;}
void Delay_Init(void){/* The continuous SysTick clock was initialized by bsp_init. */}
void Delay_Us(uint32_t n){uint32_t start=ab_clock(),ticks=(SystemCoreClock/1000000)*n;while((uint32_t)(ab_clock()-start)<ticks){}}
void Delay_Ms(uint32_t n){while(n--)Delay_Us(1000);}
int bsp_read(uint8_t *byte){if(ab_cdc_online())return ab_cdc_read(byte);if(rx_tail==rx_head)return 0;*byte=rx[rx_tail];rx_tail=(rx_tail+1)&511;return 1;}
int bsp_write(const uint8_t *bytes,unsigned length){
    if(ab_cdc_online())return ab_cdc_write(bytes,length);
    unsigned i,free_bytes=(tx_tail-tx_head-1)&2047;
    if(length>free_bytes){bsp_tx_drop++;return 0;}
    for(i=0;i<length;i++){tx[tx_head]=bytes[i];tx_head=(tx_head+1)&2047;}
    USART_ITConfig(USART1,USART_IT_TXE,ENABLE);return 1;
}
int bsp_key_pressed(void){return GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_2)==Bit_RESET;}
void bsp_led(int active){if(active)GPIO_ResetBits(GPIOA,GPIO_Pin_0);else GPIO_SetBits(GPIOA,GPIO_Pin_0);}
