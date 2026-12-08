/* MHF 10a68110 latches each cancel's four predicates independently; 10a68090
 * checks step, kind, loop and frame. GU's three frame fields cannot represent
 * loop-qualified ends. Only generated scoped
 * tables use these hooks; all other calls retain the original GU implementation.
 * Native 281388 callers: 2ea984 input range, 2eb298 transition range.
 * R8 is command row index. Source buffer/go close times must be identical.
 *
 * beta.7 exit rules (msbuild.py exit_rule; notes/mechanics.md "Exit windows"):
 * `delay` 60-Hz frames of action clock after `exit` (the move's last hit),
 * mode 1 also opens the cancel then (roll and follow-ups no later than other
 * weapons; presses are taken `lead` frames before, as MHF's own lead), mode 2
 * opens it only once MHF's own window has also passed (the walk). MHF's close
 * times are unchanged. */
#include "ms.h"
struct window_time { uint16_t step; uint8_t kind; int8_t cond; uint16_t frame,loop; };
struct window_rule { struct window_time time[4],exit; uint8_t mode,delay,lead; };
struct window_table { uint16_t action,table,first; uint8_t step,nrules,nrows; uint16_t row_first; };
#include "cancel_windows.inc"
struct window_owner { uint8_t *p; uint16_t action,log_loop; int log_bucket,log_step; uint32_t passed[4],log_bits[4];
    uint32_t hit,exit_logged; float exit_at[32]; };
static struct window_owner owners[MS_PLAYERS];

void ms_cancel_windows_reset(uint8_t *p)
{
    for(unsigned i=0;i<MS_PLAYERS;i++)if(owners[i].p==p)owners[i].p=0;
}

static int time_passed(uint8_t *p,const struct ms_state *s,const struct window_time *t)
{
    unsigned step=FIELD(uint8_t,p,5);
    if(step>t->step+1u)return 1;
    if(step<t->step+1u)return 0;
    if(t->kind==1)return 1;
    if(t->kind==2)return 0;
    /* Positive time-condition fields are rejected by the source binder. */
    if(s->loops>t->loop)return 1;
    if(s->loops<t->loop)return 0;
    return MS_REACHED(p,(float)t->frame);
}

static int gate(uint8_t *p,unsigned row,unsigned phase,int *out)
{
    struct ms_state *s=ms_find(p);
    if(!s || FIELD(uint16_t,p,0x2506)!=0x10 || FIELD(uint16_t,p,0x250a)!=s->action)return 0;
    uint8_t *info=FIELD(uint8_t *,p,0x13c4);
    if(!info || info[0x4d4]!=MS_CLASS || FN(ms_p_t,0x27b918)(p))return 0;
    const struct window_table *t=0;
    for(unsigned i=0;i<sizeof window_tables/sizeof *window_tables;i++) {
        const struct window_table *q=&window_tables[i];
        if(q->action==s->action && q->step+1u==FIELD(uint8_t,p,5) && q->table==FIELD(uint32_t,p,0x24ac)) {t=q;break;}
    }
    if(!t || row>=t->nrows)return 0;
    struct window_owner *owner=0,*free_=0;
    for(unsigned i=0;i<MS_PLAYERS;i++) {
        if(owners[i].p==p)owner=&owners[i];
        if(!free_ && (!owners[i].p || !ms_find(owners[i].p)))free_=&owners[i];
    }
    if(!owner) {
        if(!free_)return 0;
        owner=free_;owner->p=p;owner->action=s->action;
        owner->log_bucket=owner->log_step=-1;owner->log_loop=0xffff;
        owner->hit=owner->exit_logged=0;
        for(unsigned i=0;i<4;i++) {owner->passed[i]=0;owner->log_bits[i]=~0u;}
    }
    if(owner->action!=s->action)return 0; /* action_start must reset before reuse */
    for(unsigned i=0;i<t->nrules;i++) {
        const struct window_rule *r=&window_rules[t->first+i];
        uint32_t bit=1u<<i;
        for(unsigned j=0;j<4;j++)
            if(!(owner->passed[j]&bit) && time_passed(p,s,&r->time[j]))owner->passed[j]|=bit;
        if(r->mode && !(owner->hit&bit) && time_passed(p,s,&r->exit)) {
            owner->hit|=bit;
            owner->exit_at[i]=s->action_clock+r->delay;
        }
    }
    int bucket=(int)MS_FRAME(p)/10;
    int changed=0;
    for(unsigned i=0;i<4;i++)changed|=owner->passed[i]!=owner->log_bits[i];
    if(bucket!=owner->log_bucket || owner->log_step!=t->step || owner->log_loop!=s->loops || changed) {
        static unsigned n;
        if(n++<160)logf("ms-window: action %u step %u loop %u frame %d",s->action,t->step,s->loops,(int)MS_FRAME(p));
        owner->log_bucket=bucket;owner->log_step=t->step;owner->log_loop=s->loops;
        for(unsigned i=0;i<4;i++)owner->log_bits[i]=owner->passed[i];
    }
    unsigned rule=window_rows[t->row_first+row],open=phase==2?2:0,close=open+1;
    const struct window_rule *r=&window_rules[t->first+rule];
    uint32_t bit=1u<<rule;
    unsigned opened=!!(owner->passed[open]&bit);
    unsigned closed=!!(owner->passed[close]&bit);
    if(r->mode) {
        float early=phase==2?0.0f:(float)r->lead;           /* the input buffer opens a lead ahead */
        unsigned late=(owner->hit&bit) && s->action_clock>=owner->exit_at[rule]-early;
        if(late && phase==2 && !(owner->exit_logged&bit) && !closed) {
            owner->exit_logged|=bit;
            static unsigned n;
            if(n++<240)logf("ms-exit: action %u cancel %u mode %u open at clock %d frame %d",
                s->action,rule,r->mode,(int)s->action_clock,(int)MS_FRAME(p));
        }
        opened=r->mode==1?opened||late:opened&&late;
    }
    *out=opened && !closed;
    return 1;
}

int ms_local_cancel_range_c(uint32_t *regs,unsigned row)
{
    uint32_t caller=regs[LR]-g_main_base;
    if(caller!=0x2ea984 && caller!=0x2eb298)return 0;
    int value;
    if(!gate((uint8_t *)(uintptr_t)regs[R0],row,caller==0x2eb298?2:0,&value))return 0;
    uint8_t *p=(uint8_t *)(uintptr_t)regs[R0];
    if(caller==0x2ea984 && row==0 && (FIELD(uint16_t,p,0x13f8)&0x80)) {
        static unsigned n;
        if(n++<16)logf("ms-window: roll input frame %d loop %u",(int)MS_FRAME(p),ms_find(p)->loops);
    }
    regs[R0]=(uint32_t)value;
    return 1;
}
