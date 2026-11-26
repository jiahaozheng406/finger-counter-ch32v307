/* Adapt the official USB CDC example directly to AirBall, with no UART2 hardware. */
#include "airball_cdc.h"
#include "UART.h"
#include "bsp.h"
volatile UART_CTL Uart;
__attribute__((aligned(4))) uint8_t UART2_Tx_Buf[DEF_UARTx_TX_BUF_LEN];
static uint16_t read_offset;
static uint8_t upload[2048];
static uint16_t up_head,up_tail;
void UART2_ParaInit(uint8_t mode){
    (void)mode;memset((void*)&Uart,0,sizeof(Uart));read_offset=0;up_head=up_tail=0;
    Uart.Com_Cfg[0]=0x00;Uart.Com_Cfg[1]=0xc2;Uart.Com_Cfg[2]=0x01;Uart.Com_Cfg[6]=8;
    Uart.Rx_TimeOutMax=DEF_UARTx_RX_TIMEOUT;
}
void UART2_USB_Init(void){/* Line coding is metadata for native USB CDC, not a GPIO UART reconfiguration. */}
void ab_cdc_init(void){Delay_Init();UART2_ParaInit(1);USBFS_RCC_Init();USBFS_Device_Init(ENABLE);}
int ab_cdc_online(void){return USBFS_DevEnumStatus && USBFS_DevConfig;}
int ab_cdc_read(uint8_t *byte){
    uint16_t pack,length;
    if(!ab_cdc_online()||!Uart.Tx_RemainNum)return 0;
    pack=Uart.Tx_DealNum;length=Uart.Tx_PackLen[pack];
    if(read_offset<length){*byte=UART2_Tx_Buf[pack*DEF_USB_FS_PACK_LEN+read_offset++];}
    else length=0;
    if(!length||read_offset>=length){
        NVIC_DisableIRQ(USBFS_IRQn);
        Uart.Tx_DealNum=(pack+1)%DEF_UARTx_TX_BUF_NUM_MAX;Uart.Tx_RemainNum--;read_offset=0;
        if(Uart.USB_Down_StopFlag && Uart.Tx_RemainNum<DEF_UARTx_TX_BUF_NUM_MAX/2){
            Uart.USB_Down_StopFlag=0;USBFSD->UEP2_RX_CTRL=(USBFSD->UEP2_RX_CTRL&~USBFS_UEP_R_RES_MASK)|USBFS_UEP_R_RES_ACK;
        }
        NVIC_EnableIRQ(USBFS_IRQn);
    }
    return length?1:0;
}
int ab_cdc_write(const uint8_t *bytes,unsigned length){
    unsigned i,free_bytes=(up_tail-up_head-1)&2047;
    if(length>free_bytes){bsp_tx_drop++;return 0;}
    for(i=0;i<length;i++){upload[up_head]=bytes[i];up_head=(up_head+1)&2047;}
    return 1;
}
void ab_cdc_poll(void){
    uint8_t packet[64];unsigned count=0,i;
    if(!ab_cdc_online()||USBFS_Endp_Busy[DEF_UEP3]||up_tail==up_head)return;
    while(count<64&&((up_tail+count)&2047)!=up_head){packet[count]=upload[(up_tail+count)&2047];count++;}
    if(!USBFS_Endp_DataUp(DEF_UEP3,packet,count,DEF_UEP_CPY_LOAD)){
        for(i=0;i<count;i++)up_tail=(up_tail+1)&2047;
    }
}
