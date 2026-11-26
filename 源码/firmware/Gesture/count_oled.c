#include "bsp.h"
#include "airball_cdc.h"
#include "protocol.h"
#include "finger_count.h"
#include "../Display/oled_spi.h"
#include <stdio.h>
#include <string.h>
static uint8_t packet[12300],screen[8];
static unsigned used,expected,runs,crc_errors,timeouts,streak;
static int previous=-1,display=-1;
static uint32_t last_byte,last_frame,last_confirmed;
static const uint8_t glyph[6][7]={{0},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30}};
static void tx(const char *s){bsp_write((const uint8_t*)s,(unsigned)strlen(s));}
static void show(int n){unsigned i;if(n==display)return;memset(screen,0,8);if(n>=1&&n<=5)for(i=0;i<7;i++)screen[i]=glyph[n][i]<<2;oled_spi_draw(screen);display=n;}
static void error(unsigned seq,const char *why){char s[100];snprintf(s,sizeof(s),"{\"seq\":%u,\"error\":\"%s\"}\r\n",seq,why);tx(s);}
static void status(unsigned seq){char s[320];snprintf(s,sizeof(s),"{\"seq\":%u,\"fw\":\"FingerCount4\",\"ready\":1,\"input\":\"rgb565_64\",\"algorithm\":\"contour_count\",\"model_bytes\":0,\"runs\":%u,\"digit\":%d,\"crc_errors\":%u,\"timeouts\":%u,\"display_enabled\":1,\"baud\":460800}\r\n",seq,runs,display,crc_errors,timeouts);tx(s);}
static int stabilize(int count,uint32_t now){
    last_frame=now;
    if(count!=previous){previous=count;streak=1;}
    else if(streak<3)streak++;
    if(count>0&&(count==display||streak>=(display<0?2u:3u))){
        last_confirmed=now;
        show(count);
        return 1;
    }
    if(display>0&&((count<0&&streak>=3)||(uint32_t)(now-last_confirmed)>=1250))show(-1);
    return 0;
}
static void received(void){
    unsigned seq=ab_u16(packet+4),len=ab_u16(packet+8),kind=packet[6];
    if(ab_crc(packet,10+len)!=ab_u16(packet+10+len)){crc_errors++;error(seq,"CRC");return;}
    if(kind==36||kind==37){
        FingerCount r;char s[420];uint32_t begin=bsp_ms(),elapsed;int accepted;
        if(kind==37){
            unsigned i=4096;uint8_t *p=packet+10;
            while(i--){
                unsigned v=p[2*i]|((unsigned)p[2*i+1]<<8),rr=(v>>11)&31,gg=(v>>5)&63,bb=v&31;
                p[3*i]=(uint8_t)((rr<<3)|(rr>>2));p[3*i+1]=(uint8_t)((gg<<2)|(gg>>4));p[3*i+2]=(uint8_t)((bb<<3)|(bb>>2));
            }
        }
        finger_count(packet+10,&r);elapsed=bsp_ms()-begin;runs++;
        accepted=stabilize(r.count,bsp_ms());
        snprintf(s,sizeof(s),"{\"seq\":%u,\"source\":\"BOARD_FINGER_CONTOUR\",\"digit\":%d,\"display_digit\":%d,\"accepted\":%d,\"infer_ms\":%lu,\"area\":%u,\"palm\":[%u,%u,%u],\"tips\":[[%u,%u],[%u,%u],[%u,%u],[%u,%u],[%u,%u]]}\r\n",seq,r.count,display,accepted,(unsigned long)elapsed,r.area,r.cx,r.cy,r.radius,r.tips[0][0],r.tips[0][1],r.tips[1][0],r.tips[1][1],r.tips[2][0],r.tips[2][1],r.tips[3][0],r.tips[3][1],r.tips[4][0],r.tips[4][1]);tx(s);return;
    }
    if(kind==17){previous=-1;streak=0;show(-1);}
    status(seq);
}
int main(void){
    bsp_init();oled_spi_init(0);display=-2;show(-1);status(0);
    for(;;){uint8_t b;unsigned budget=512;ab_cdc_poll();
        if(streak&&(uint32_t)(bsp_ms()-last_frame)>=1500){previous=-1;streak=0;show(-1);}
        if(used&&(uint32_t)(bsp_ms()-last_byte)>1000){used=expected=0;timeouts++;}
        while(budget--&&bsp_read(&b)){
            last_byte=bsp_ms();
            if(used<4){if(b==(uint8_t)"DGT1"[used])packet[used++]=b;else{used=b=='D'?1:0;if(used)packet[0]='D';}continue;}
            packet[used++]=b;
            if(used==10){unsigned kind=packet[6],len=ab_u16(packet+8);
                if(packet[7]||!((kind==36&&len==12288)||(kind==37&&len==8192)||((kind==16||kind==17)&&len==0))){error(ab_u16(packet+4),"HEADER");used=expected=0;continue;}expected=len+12;
            }
            if(expected&&used==expected){received();used=expected=0;}
        }
    }
}
