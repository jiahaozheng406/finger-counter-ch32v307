#ifndef AB_PROTOCOL_H
#define AB_PROTOCOL_H
#include <stdint.h>
#ifdef _WIN32
#define AB_WIRE_API __declspec(dllexport)
#else
#define AB_WIRE_API
#endif
#define AB_PACKET_MAX 150
enum { PK_HELLO=1,PK_HELLO_ACK,PK_INPUT,PK_COMMAND,PK_PARAMS,PK_STATE,PK_EVENT,PK_ACK,PK_PING,PK_PONG,PK_EVENT_ACK,PK_FEATURES };
typedef struct { uint8_t bytes[AB_PACKET_MAX];uint16_t used;uint32_t crc_errors,discarded; } ABParser;
typedef struct { uint8_t type;uint16_t length,seq;uint32_t session,generation,stamp;const uint8_t *payload; } ABPacket;
AB_WIRE_API uint16_t ab_crc(const uint8_t *data,unsigned len);
AB_WIRE_API unsigned ab_encode(uint8_t *out,const ABPacket *packet);
AB_WIRE_API int ab_parse(ABParser *parser,uint8_t byte,ABPacket *packet);
/* 0=new, 1=duplicate, -1=old. Transaction IDs advance only on controls. */
AB_WIRE_API int ab_transaction_status(uint32_t incoming,uint32_t previous,uint8_t have_previous);
uint16_t ab_u16(const uint8_t *p);
uint32_t ab_u32(const uint8_t *p);
float ab_f32(const uint8_t *p);
void ab_put16(uint8_t *p,uint16_t value);
void ab_put32(uint8_t *p,uint32_t value);
void ab_putf(uint8_t *p,float value);
#endif
