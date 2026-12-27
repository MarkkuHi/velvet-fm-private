/* SPDX-License-Identifier: GPL-3.0-only */
#include "scene_rabbits.h"
static struct { int phase, quiet, age, frame[4], last[4]; uint16_t lut[32]; } rb;
static const int rb_top[4]={55,53,107,96},rb_left[4]={32,86,158,70};
static const int rb_delay[3]={4750,2600,7200};
static void rabbits_open(void){
 int i;
 inflate(RABBITS_BG,big,57600); todo=0; p1.set=-1;
 rb.phase=rb.quiet=rb.age=0;
 for(i=0;i<4;i++){rb.frame[i]=i==3?0:7;rb.last[i]=-1;}
 for(i=0;i<32;i++){
  const uint8_t *p=RABBITS_SPR_PAL+i*3;
  rb.lut[i]=rgb(p[0],p[1],p[2]);
 }
}
static void rabbits_clock(int32_t dt){
 int held=hands_on(), i, q, t=mood/128;
 rb.quiet=held?0:clampi(rb.quiet+dt,0,30000);
 q=rb.quiet;
 rb.age=q?0:clampi(rb.age+dt,0,2000);
 if(!q)rb.phase=(rb.phase+dt*clampi(G.bpm,40,100))%120000;
 int v=absi(rb.phase-60000)/5000;
 rb.frame[3]=12-v;
 for(i=0;i<3;i++){
  int f=rb.frame[i];
  if(q){int goal=7-clampi((q-rb_delay[i])/160,0,7); if(f>goal)f=goal;}
  else if(f<7 && rb.age>i*110 && rb.age/80>f)f++;
  rb.frame[i]=f;
 }
 for(i=0;i<4;i++){
  int fr=rb.frame[i];
  if(fr!=rb.last[i]){
   int first=i==3?8:0;
   inflate(RABBITS_SPR_Z+RABBITS_SPR_AT[first+fr],pa1+i*1584,i==3?1188:1584);
   rb.last[i]=fr;
  }
 }
 for(i=0;i<80;i++){
  int g=i>>4, gain=256, tint=0;
  if(g==RABBITS_G_FLOORLAMP){tint=t;gain=q>=9400?150:256;}
  if(g==RABBITS_G_TABLELAMP)gain=q>=1800?108:q?224:208+((se.hit>>9)&~31);
  const uint8_t *c=RABBITS_PAL+3*i;
  if(g==RABBITS_G_FLOORLAMP){int w=clampi(c[1]-96,0,64); gain=256+(gain-256)*w/64; tint=tint*w/64;}
  if(g==RABBITS_G_TABLELAMP && c[0]<96)gain=256;
  npal[i]=rgb(c[0]*(gain+9*tint)>>8,c[1]*gain>>8,c[2]*(gain-6*tint)>>8);
 }
}
static uint32_t rabbits_sum(int strip){
 uint32_t h=1;
 for(int i=0;i<4;i++)if(touches(strip,rb_top[i],rb_top[i]+(i==3?26:43)))MIX(h,rb.frame[i]+1);
 return h;
}
static void rabbits_over(void){
 for(int i=0;i<4;i++){
  int w=i==3?44:36,h=i==3?27:44;
  for(int y=sy;y<sy+STRIP;y++){
   int j=y-rb_top[i];if(j<0||j>=h)continue;
   uint16_t *d=sb+(y-sy)*240+rb_left[i];
   const uint8_t *row=pa1+1584*i+w*j;
   for(int x=0;x<w;x++){
    int k=row[(i==1||i==2)?w-1-x:x];
    if(k)d[x]=rb.lut[(i==3?16:0)+k];
   }
  }
 }
}
