/* 3.3V SPI OLED diagnostic. D0=PA5 D1=PA7 RES=PA6 DC=PA8 CS=PA4.
 * Controller is not read back. SSD1306/SH1106 are explicit trial profiles.
 * Register sequences checked against controller documentation and Adafruit drivers.
 */
#include "oled_spi.h"
#include "bsp.h"
#include <string.h>
void Delay_Us(uint32_t n);
void Delay_Ms(uint32_t n);
static uint8_t framebuffer[1024];
static unsigned selected_profile;
static void send_bytes(const uint8_t *data,unsigned count,int is_data){
    unsigned i;GPIO_WriteBit(GPIOA,GPIO_Pin_8,is_data?Bit_SET:Bit_RESET);
    GPIO_ResetBits(GPIOA,GPIO_Pin_4);
    while(count--){
        uint8_t value=*data++;
        for(i=0;i<8;i++){
            GPIO_ResetBits(GPIOA,GPIO_Pin_5);
            GPIO_WriteBit(GPIOA,GPIO_Pin_7,(value&0x80)?Bit_SET:Bit_RESET);
            Delay_Us(2);GPIO_SetBits(GPIOA,GPIO_Pin_5);Delay_Us(2);value<<=1;
        }
    }
    GPIO_ResetBits(GPIOA,GPIO_Pin_5);GPIO_SetBits(GPIOA,GPIO_Pin_4);
}
void oled_spi_init(unsigned profile){
    GPIO_InitTypeDef g={0};selected_profile=profile;
    GPIO_SetBits(GPIOA,GPIO_Pin_4|GPIO_Pin_6);
    GPIO_ResetBits(GPIOA,GPIO_Pin_5|GPIO_Pin_7|GPIO_Pin_8);
    g.GPIO_Pin=GPIO_Pin_4|GPIO_Pin_5|GPIO_Pin_6|GPIO_Pin_7|GPIO_Pin_8;
    g.GPIO_Mode=GPIO_Mode_Out_PP;g.GPIO_Speed=GPIO_Speed_2MHz;GPIO_Init(GPIOA,&g);
    Delay_Ms(20);GPIO_ResetBits(GPIOA,GPIO_Pin_6);Delay_Ms(10);GPIO_SetBits(GPIOA,GPIO_Pin_6);Delay_Ms(20);
    {
        const uint8_t common[]={0xae,0xd5,0x80,0xa8,0x3f,0xd3,0x00,0x40,0xa1,0xc8,0xda,0x12,0x81,0x20};
        const uint8_t ssd[]={0x8d,0x14,0x20,0x02,0xd9,0xf1,0xdb,0x40,0x2e};
        const uint8_t sh[]={0xad,0x8b,0xd9,0x22,0xdb,0x35};
        const uint8_t end[]={0xa4,0xa6,0xaf};
        send_bytes(common,sizeof(common),0);
        if(profile==1)send_bytes(sh,sizeof(sh),0);else send_bytes(ssd,sizeof(ssd),0);
        send_bytes(end,sizeof(end),0);
    }
}
void oled_spi_draw(const uint8_t rows[8]){
    unsigned x,y,dx,dy,page;memset(framebuffer,0,sizeof(framebuffer));
    /* 8x8 logical glyph enlarged to56x56, centered in the assumed128x64 screen. */
    for(y=0;y<8;y++)for(x=0;x<8;x++)if(rows[y]&(0x80u>>x)){
        for(dy=0;dy<7;dy++)for(dx=0;dx<7;dx++){
            unsigned xx=36+x*7+dx,yy=4+y*7+dy;
            framebuffer[(yy/8)*128+xx]|=(uint8_t)(1u<<(yy%8));
        }
    }
    for(page=0;page<8;page++){
        uint8_t cmd[]={(uint8_t)(0xb0+page),(uint8_t)(selected_profile==1?0x02:0x00),0x10};
        send_bytes(cmd,sizeof(cmd),0);send_bytes(framebuffer+128*page,128,1);
    }
}
