/* Link the actual shared + MS module; only logging/libc are test fixtures. */
#include "ms.h"
uint32_t g_main_base=0x200000;
void logf(const char *fmt,...) {(void)fmt;}
void __aeabi_memclr4(void *p,uint32_t n) {volatile uint8_t *q=p;while(n--)*q++=0;}
void __aeabi_memcpy4(void *dst,const void *src,uint32_t n) {uint8_t *d=dst;const uint8_t *s=src;while(n--)*d++=*s++;}
uint32_t wp_it_state(uint8_t *p,unsigned stamp)
{struct ms_state *s=ms_find(p);if(s && stamp)s->fired=stamp;return (uint32_t)s;}
uint32_t wp_it_size(void) {return sizeof(struct ms_state);}
uint32_t wp_it_name(uint8_t *row,unsigned lv)
{return ((uint32_t (*)(uint8_t *,unsigned))(*(uint32_t **)row)[0xbc/4])(row,lv);}
uint32_t wp_it_type(uint8_t *row)
{return ((uint32_t (*)(uint8_t *))(*(uint32_t **)row)[0x18/4])(row);}
uint32_t wp_it_slot(uint8_t *p,unsigned slot)
{return ((uint32_t (*)(uint8_t *))(*(uint32_t **)p)[slot])(p);}
void wp_it_owned_attack(uint8_t *p,unsigned slot,int replacement)
{
    struct ms_state *s=ms_find(p);uint8_t *a=p+0x3020+slot*0xb8;
    s->armed[slot]=12;s->armed_resource[slot]=(const uint8_t *)0x0c180000;s->armed_shape[slot]=7;
    FIELD(uint8_t *,a,0xc)=FIELD(uint8_t *,a,0x70)=p;
    FIELD(const uint8_t *,a,0x84)=s->armed_resource[slot]+replacement;
    FIELD(uint32_t,a,0x88)=7;FIELD(uint8_t,a,5)=1;
    FIELD(float,a,0x5c)=FIELD(float,a,0x60)=100;
}
void wp_it_carrier(uint8_t *p,void *proxy,unsigned id)
{struct ms_state *s=ms_find(p);s->mk_c.h[0]=proxy;s->mk_c.id[0]=(uint16_t)id;}
