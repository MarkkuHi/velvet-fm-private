/* SPDX-License-Identifier: GPL-3.0-only */
#include "scene_bedroom.h"
/* 0.5.1: he does not wait for silence any more, a chord always lies there now. He comes while you play, BR_WAIT after the last time.
   When he has been all the way up for a while, the next key sends him down again. */
#define BR_WAIT 4000
#define BR_TOP 24000
static int br_ms, br_last, br_go;
static uint32_t br_seen;
static uint8_t br_col[128], br_step[128];
static int br_l,br_r,br_up,br_grin,br_dx,br_zoom;
static uint16_t br_lut[16];
static void bedroom_open(void){
  int i;
  br_ms=0; br_last=-1; br_go=0; br_seen=presses;
  inflate(BEDROOM_BG,big,57600);
  todo=0; p1.set=-1;
  inflate(BEDROOM_SPR_Z,pa1,sizeof pa1);
  for(i=1;i<16;i++){
    const uint8_t *p=BEDROOM_SPR_PAL+i*3;
    br_lut[i]=rgb(p[0],p[1],p[2]);
  }
}
static void bedroom_clock(int32_t dt){
  int q, i, t=mood/128, new_key=br_seen!=presses;
  br_seen=presses;
  if(br_ms>=BR_TOP && new_key)br_go=1;
  br_ms=br_go?br_ms-dt*8:clampi(br_ms+dt,-BR_WAIT,BR_TOP);
  if(br_ms<=0 && br_go){ br_go=0; br_ms=-BR_WAIT; }
  q=br_ms;
  int light[]={256,q>6000?144:256,q>15500?82:q>9000?145:224+((se.kick>>10)&~15),256};
  for(i=0;i<64;i++){
    const uint8_t *p=BEDROOM_PAL+i*3;
    int a=light[i>>4], b=i>=48?t:0;
    npal[i]=rgb(p[0]*(a+10*b)>>8,p[1]*a>>8,p[2]*(a-7*b)>>8);
  }
  br_l=q<3000?0:clampi(5+(q-3000)/130,5,18);
  br_r=clampi((q-4200)/100,0,18);
  br_up=clampi((q-8200)/122,0,35)+clampi((q-13800)/97,0,19);
  br_zoom=clampi((q-15400)/90,0,16);
  br_dx=br_up>0?clampi(5-br_up/4,-4,5)+clampi((q-15300)/100,0,4):0;
  /* Keep the grip anchored. Taper head motion through the shoulders.
     At the outside of either sleeve the mapping is exactly 1:1. */
  int pose=br_zoom*16+br_dx+5;
  if(pose!=br_last)for(i=0;i<128;i++){
    int u=i-64, w=clampi(49-absi(u),0,24);
    int scale=64+(w*br_zoom+12)/24;
    int offset=(u*24-br_dx*w)*64;
    br_col[i]=(uint8_t)(64+(offset+(offset<0?-12:12)*scale)/(24*scale));
    br_step[i]=(uint8_t)((8192+scale/2)/scale);
  }
  br_last=pose;
  br_grin=clampi((q-17200)/360,0,6);
}
static uint32_t bedroom_sum(int strip){
  uint32_t h=1;
  if(touches(strip,142,182)){ MIX(h,br_l); MIX(h,br_r); }
  if(touches(strip,84,164)){ MIX(h,br_up); MIX(h,br_dx); MIX(h,br_zoom); MIX(h,br_grin); }
  return h;
}
static void bedroom_over(void){
  int y,x,a,b,k;
  if(!br_l)return;
  for(y=sy;y<sy+STRIP;y++){
    uint16_t *d=sb+(y-sy)*240;
    if(br_up>=33 && y>=157 && y<165){
      int span=clampi(br_up-32,0,9)+(y-157);
      for(int j=-span;j<=span;j++){
        d[75+j]=rgb(23,20,42);
        d[165+j]=rgb(23,20,42);
      }
    }
    if(br_up && y<165 && y>=84){
      for(x=56;x<184;x++){
        a=br_col[x-56];
        b=br_up-1-(((164-y)*br_step[x-56]+64)>>7);
        if(b<0)continue;
        /* The grip is drawn separately below. Never draw a second hand. */
        if(b>=46 && (a<36||a>91))continue;
        k=pa1[b*128+a];
        if(!k)continue;
        d[x]=br_lut[k];
        if((a==57||a==70)&&b==31)d[x]=rgb(230,216,198);
        if(b>=43&&b<=48&&absi(a-63)<7){
          int z=absi(a-63),lip=46-z/3;
          if(b==lip)d[x]=rgb(44,14,26);
          if(br_grin && z<br_grin && b==lip)d[x]=rgb(238,186,149);
          if(br_grin>=4 && z<br_grin && b==lip+1)d[x]=rgb(42,16,27);
        }
      }
    }
    for(int side=0;side<2;side++){
      int p=side?br_r:br_l;
      if(!p||y<165-p/2||y>=165+p/2+(p&1))continue;
      b=46+(y-165+p/2)*18/p;
      for(a=side?92:0;a<(side?128:36);a++){
        k=pa1[128*b+a]; if(!k)continue;
        x=56+a;
        if(y<165 && br_up<45 && (a<4||a>123||(a>32&&a<95)))continue;
        d[x]=br_lut[k];
      }
    }
  }
}
