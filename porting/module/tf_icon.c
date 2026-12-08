/* Identity survives here; never infer a Tonfa from type12 alone. */
#include "ms.h"
extern int tf_equipment_is_base(const void *);
static int entry(const uint8_t *e)
{if(!e)return 0;struct wp_identity id=wp_resolve(FIELD(uint16_t,e,4)&31u,FIELD(uint16_t,e,6));return wp_is_tonfa(id)&&wp_populated(id);}
static int selected(const uint8_t *w)
{if(!w)return 0;struct wp_identity id=wp_resolve(FIELD(uint16_t,w,0x5c),FIELD(uint16_t,w,0x5e));return wp_is_tonfa(id)&&wp_populated(id);}
/* Entry-tail hook: original words are ldrb r0,[r0,r1]; bx lr. Only known
 * equipment-bearing callers are eligible; category-only callers stay MS. */
int wp_tf_icon_type_c(uint32_t *r,uint32_t r7,uint32_t r5)
{
 if(!wp_custom_type(r[R1]))return 0;unsigned lr=r[LR]-MAIN_BASE; /* L1-A */
 int tf=lr==0x56ebb8?tf_equipment_is_base((void *)(uintptr_t)r7):lr==0x72c84c?entry((void *)(uintptr_t)r5):0;
 if(!tf)return 0;r[R0]=122;return 1;
}
/* Full r0-r12/LR observer frames; continuation executes both native words. */
void wp_tf_icon_box_c(uint32_t *r,const uint8_t *sp)
{(void)sp;if(tf_equipment_is_base((void *)(uintptr_t)r[6]))r[0]=122;}
void wp_tf_icon_forge_c(uint32_t *r,const uint8_t *sp)
{(void)sp;if(tf_equipment_is_base((void *)(uintptr_t)r[6]))r[0]=122;}
void wp_tf_icon_equipped_c(uint32_t *r,const uint8_t *sp)
{(void)sp;if(entry((void *)(uintptr_t)r[5]))r[0]=122;}
void wp_tf_icon_upgrade_c(uint32_t *r,const uint8_t *sp)
{(void)sp;if(selected((void *)(uintptr_t)r[5]))r[0]=122;}
void wp_tf_icon_upgrade_alt_c(uint32_t *r,const uint8_t *sp)
{(void)sp;if(selected((void *)(uintptr_t)r[4]))r[0]=122;}
void wp_tf_icon_detail_c(uint32_t *r,const uint8_t *sp)
{(void)sp;if(selected((void *)(uintptr_t)r[4]))r[0]=122;}
