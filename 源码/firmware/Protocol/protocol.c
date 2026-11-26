#include "protocol.h"
#include <string.h>
uint16_t ab_u16(const uint8_t *p){return (uint16_t)(p[0]|((uint16_t)p[1]<<8));}
int ab_transaction_status(uint32_t incoming,uint32_t previous,uint8_t have_previous){
    if(!have_previous)return 0;
    if(incoming==previous)return 1;
    return (int32_t)(incoming-previous)<0?-1:0;
}
uint32_t ab_u32(const uint8_t *p){return p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
float ab_f32(const uint8_t *p){uint32_t x=ab_u32(p);float f;memcpy(&f,&x,4);return f;}
void ab_put16(uint8_t *p,uint16_t x){p[0]=(uint8_t)x;p[1]=(uint8_t)(x>>8);}
void ab_put32(uint8_t *p,uint32_t x){unsigned i;for(i=0;i<4;i++)p[i]=(uint8_t)(x>>(8*i));}
void ab_putf(uint8_t *p,float f){uint32_t x;memcpy(&x,&f,4);ab_put32(p,x);}
uint16_t ab_crc(const uint8_t *data,unsigned len){uint16_t crc=0xffff;unsigned i;while(len--){crc^=(uint16_t)*data++<<8;for(i=0;i<8;i++)crc=(uint16_t)(crc&0x8000?(crc<<1)^0x1021:crc<<1);}return crc;}
unsigned ab_encode(uint8_t *out,const ABPacket *p){
    unsigned n=20+p->length;if(p->length>128)return 0;
    out[0]=0xaa;out[1]=0x55;out[2]=5;out[3]=p->type;ab_put16(out+4,p->length);ab_put16(out+6,p->seq);
    ab_put32(out+8,p->session);ab_put32(out+12,p->generation);ab_put32(out+16,p->stamp);
    if(p->length)memcpy(out+20,p->payload,p->length);
    ab_put16(out+n,ab_crc(out+2,n-2));return n+2;
}
int ab_parse(ABParser *p,uint8_t byte,ABPacket *packet){
    unsigned total;
    /* Payload remains valid until the next call; move completed packet now. */
    if(p->used==0xffff)p->used=0;
    if(p->used>=AB_PACKET_MAX){p->used=0;p->discarded++;}
    p->bytes[p->used++]=byte;
    while(p->used>=2){
        if(p->bytes[0]!=0xaa||p->bytes[1]!=0x55){memmove(p->bytes,p->bytes+1,--p->used);p->discarded++;continue;}
        if(p->used<20)return 0;
        if(p->bytes[2]!=5||ab_u16(p->bytes+4)>128){memmove(p->bytes,p->bytes+1,--p->used);p->discarded++;continue;}
        total=22+ab_u16(p->bytes+4);if(p->used<total)return 0;
        if(ab_crc(p->bytes+2,total-4)!=ab_u16(p->bytes+total-2)){memmove(p->bytes,p->bytes+1,--p->used);p->crc_errors++;continue;}
        packet->type=p->bytes[3];packet->length=ab_u16(p->bytes+4);packet->seq=ab_u16(p->bytes+6);
        packet->session=ab_u32(p->bytes+8);packet->generation=ab_u32(p->bytes+12);packet->stamp=ab_u32(p->bytes+16);packet->payload=p->bytes+20;
        p->used=0xffff;return 1;
    }
    return 0;
}
