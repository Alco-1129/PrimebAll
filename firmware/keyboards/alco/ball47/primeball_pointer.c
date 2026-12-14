// SPDX-License-Identifier: GPL-2.0-or-later
#include "primeball_pointer.h"
#include <string.h>
#define SETTINGS_MAGIC 0x50430000u
static void clear_gesture(primeball_pointer_t *p) {
    p->axis=PRIMEBALL_AXIS_WAIT;
    p->pending_x=p->pending_y=p->remainder=0;
}
void primeball_pointer_load(primeball_pointer_t *p,uint32_t saved) {
    memset(p,0,sizeof(*p));p->cpi=1600;p->divisor=16;p->auto_enabled=true;
    if((saved&0xffff0000u)==0x50420000u) p->auto_enabled=saved&1u;
    if((saved&0xffff0000u)!=SETTINGS_MAGIC)return;
    unsigned units=(saved>>1)&127u;
    if(!units||units>120||(saved&0xc000u))return;
    p->auto_enabled=saved&1u;p->cpi=units*100;p->divisor=((saved>>8)&63u)+1;
}
uint32_t primeball_pointer_save(const primeball_pointer_t *p) {
    return SETTINGS_MAGIC|p->auto_enabled|((uint32_t)(p->cpi/100)<<1)|((uint32_t)(p->divisor-1)<<8);
}
bool primeball_pointer_active(const primeball_pointer_t *p) {
    for(unsigned i=0;i<PRIMEBALL_POINTER_KEYS;i++)if(p->held[i])return true;
    return false;
}
bool primeball_pointer_hold(primeball_pointer_t *p,uint8_t slot,bool pressed,bool scroll_key) {
    if(slot>=PRIMEBALL_POINTER_KEYS)return false;
    bool consumed=scroll_key||p->held[slot];
    if(pressed&&scroll_key)p->held[slot]=true;
    if(!pressed)p->held[slot]=false;
    if(!primeball_pointer_active(p))clear_gesture(p);
    return consumed;
}
void primeball_pointer_release_all(primeball_pointer_t *p) {
    memset(p->held,0,sizeof(p->held));clear_gesture(p);
}
void primeball_pointer_cpi(primeball_pointer_t *p,bool increase) {
    if(increase&&p->cpi<12000)p->cpi+=100;
    if(!increase&&p->cpi>100)p->cpi-=100;
    clear_gesture(p);
}
void primeball_pointer_speed(primeball_pointer_t *p,bool increase) {
    if(increase&&p->divisor>1)p->divisor--;
    if(!increase&&p->divisor<64)p->divisor++;
    clear_gesture(p);
}
static int32_t bounded(int32_t v) {return v>32767?32767:v< -32767?-32767:v;}
void primeball_pointer_motion(primeball_pointer_t *p,int16_t x,int16_t y,uint32_t now,int8_t *h,int8_t *v) {
    *h=*v=0;
    if(!primeball_pointer_active(p)){clear_gesture(p);return;}
    if((uint32_t)(now-p->last_motion)>=PRIMEBALL_AXIS_IDLE_MS)clear_gesture(p);
    if(!x&&!y)return;
    p->last_motion=now;
    if(p->axis==PRIMEBALL_AXIS_WAIT) {
        p->pending_x=bounded(p->pending_x+x);p->pending_y=bounded(p->pending_y+y);
        int32_t ax=p->pending_x<0?-p->pending_x:p->pending_x;
        int32_t ay=p->pending_y<0?-p->pending_y:p->pending_y;
        // Require threshold AND 3:2 dominance; ambiguous diagonals remain pending.
        if(ay>=PRIMEBALL_AXIS_THRESHOLD && ay*2>=ax*3) {
            p->axis=PRIMEBALL_AXIS_VERTICAL;p->remainder=-p->pending_y;
        } else if(ax>=PRIMEBALL_AXIS_THRESHOLD && ax*2>=ay*3) {
            p->axis=PRIMEBALL_AXIS_HORIZONTAL;p->remainder=p->pending_x;
        } else return;
        p->pending_x=p->pending_y=0;
    } else p->remainder=bounded(p->remainder+(p->axis==PRIMEBALL_AXIS_VERTICAL?-y:x));
    int32_t steps=p->remainder/p->divisor;
    if(steps>127)steps=127;
    if(steps< -127)steps=-127;
    p->remainder-=steps*p->divisor;
    if(p->axis==PRIMEBALL_AXIS_VERTICAL)*v=(int8_t)steps;
    else *h=(int8_t)steps;
}
