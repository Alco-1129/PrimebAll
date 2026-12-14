// SPDX-License-Identifier: GPL-2.0-or-later
// 32x128 portrait framebuffer; no QMK dependency so the same pixels are testable.
#include "primeball_display.h"
#include <string.h>
#include <stdio.h>
static void pixel(uint8_t *f,int x,int y) { if(x>=0&&x<32&&y>=0&&y<128) f[x+(y/8)*32]|=1u<<(y%8); }
static void rect(uint8_t *f,int x,int y,int w,int h) { for(int j=0;j<h;j++)for(int i=0;i<w;i++)pixel(f,x+i,y+j); }
// Each row occupies three bits, top row in bits 14..12.
static uint16_t glyph(char c) {
    static const uint16_t alphabet[]={0x2bed,0x6bae,0x3923,0x6b6e,0x79a7,0x79a4,0x396b,0x5bed,0x7497,0x124a,0x5bad,0x4927,0x5fed,0x5ffd,0x2b6a,0x6ba4,0x2b7b,0x6bad,0x388e,0x7492,0x5b6f,0x5b6a,0x5bfd,0x5aad,0x5a92,0x72a7};
    static const uint16_t digits[]={0x7b6f,0x2492,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf};
    if(c>='a'&&c<='z')c-=32;
    if(c>='A'&&c<='Z')return alphabet[c-'A'];
    if(c>='0'&&c<='9')return digits[c-'0'];
    switch(c){case '-':return 0x01c0;case '+':return 0x05d0;case ':':return 0x0410;case '/':return 0x12a4;case '.':return 0x0002;case '>':return 0x4524;case '<':return 0x1511;case '?':return 0x7282;case '_':return 0x0007;case '=':return 0x0e38;case '(':return 0x1491;case ')':return 0x4494;case ',':return 0x0014;default:return 0;}
}
static void text(uint8_t *f,int x,int y,const char *s) { for(;*s&&x<29;s++,x+=4){uint16_t g=glyph(*s);for(int j=0;j<5;j++)for(int i=0;i<3;i++)if(g&(1u<<(14-j*3-i)))pixel(f,x+i,y+j);} }
static void chassis(uint8_t *f) {
    for(int y=4;y<124;y++){pixel(f,0,y);pixel(f,31,y);}
    rect(f,4,0,24,1);rect(f,4,127,24,1);
    for(int i=0;i<4;i++){pixel(f,3-i,i+1);pixel(f,28+i,i+1);pixel(f,3-i,126-i);pixel(f,28+i,126-i);}
    for(int y=3;y<126;y+=121){pixel(f,4,y);pixel(f,27,y);}
}
static void digit(uint8_t *f,unsigned n) {
    static const uint8_t segments[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};uint8_t m=segments[n%10];
    if(m&1)rect(f,6,35,20,4);
    if(m&2)rect(f,25,40,4,23);
    if(m&4)rect(f,25,68,4,23);
    if(m&8)rect(f,6,92,20,4);
    if(m&16)rect(f,3,68,4,23);
    if(m&32)rect(f,3,40,4,23);
    if(m&64)rect(f,6,64,20,4);
}
void primeball_render(uint8_t f[PRIMEBALL_DISPLAY_BYTES],bool left,const primeball_display_t *d,uint32_t now,const char *(*label)(uint16_t)) {
    memset(f,0,512);chassis(f);char s[24];
    if(left){
        text(f,2,6,"PRIME");text(f,2,13,"BALL");rect(f,2,21,28,1);text(f,2,25,"LAYER");digit(f,d->layer);
        for(int i=0;i<10;i++)rect(f,2+i*3,101,2,i==d->layer?6:2);
        text(f,2,112,d->usb_left?"USB L":"USB R");text(f,2,120,d->link?"LINK OK":"NO LINK");
        return;
    }
    text(f,2,5,"BALL");text(f,2,12,d->sensor_ready?"TRACK":"INIT");rect(f,2,19,28,1);
    int dx=d->dx,dy=d->dy;
    if(dx>999)dx=999;
    if(dx< -999)dx=-999;
    if(dy>999)dy=999;
    if(dy< -999)dy=-999;
    snprintf(s,sizeof(s),"X%+04d",dx);text(f,2,23,s);snprintf(s,sizeof(s),"Y%+04d",dy);text(f,2,30,s);
    snprintf(s,sizeof(s),"C%05u",d->cpi);text(f,2,37,s);
    text(f,2,45,d->scroll_active?"SCR ON":"SCR OFF");
    snprintf(s,sizeof(s),"%c /%02u",d->scroll_axis==1?'V':d->scroll_axis==2?'H':'-',d->scroll_divisor);text(f,2,52,s);
    text(f,2,60,d->auto_enabled?"AM ON":"AM OFF");text(f,2,67,d->auto_active?"ACTIVE":"IDLE");rect(f,2,74,28,1);
    // Preserve every held physical position, including duplicate key assignments.
    // Long chords paginate as complete tokens rather than silently dropping keys.
    static char pages[56*6][8];memset(pages,0,sizeof(pages));unsigned lines=1,used=0,count=0;
    for(unsigned i=0;i<56;i++)if(d->codes[i]){
        const char *name=label(d->codes[i]);unsigned len=(unsigned)strlen(name);
        if(len>31)len=31;
        if(len>7){
            if(used){lines++;used=0;}
            for(unsigned pos=0;pos<len;){
                unsigned amount=len-pos;if(amount>6)amount=6;
                unsigned prefix=pos?1:0;
                if(prefix)pages[lines-1][0]='>';
                memcpy(pages[lines-1]+prefix,name+pos,amount);pos+=amount;
                used=prefix+amount;
                if(pos<len){lines++;used=0;}
            }
            count++;continue;
        }
        if(used&&used+1+len>7){lines++;used=0;}
        if(used)pages[lines-1][used++]=' ';
        memcpy(pages[lines-1]+used,name,len);used+=len;pages[lines-1][used]=0;count++;
    }
    unsigned total=(lines+4)/5,page=(now/1400)%total;
    snprintf(s,sizeof(s),"KEYS%02u",count);text(f,2,78,s);
    if(!count)text(f,2,86,"--");
    for(unsigned i=0;i<5&&page*5+i<lines;i++)text(f,2,86+i*6,pages[page*5+i]);
    snprintf(s,sizeof(s),"%u/%u",page+1,total);text(f,2,119,d->link?s:"STALE");
}
