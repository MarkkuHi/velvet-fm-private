/* SPDX-License-Identifier: GPL-3.0-only */
#include "scene_mill.h"
static int mill_q, mill_phase, mill_step, mill_face, mill_x, mill_rx, mill_light;
static void mill_open(void) {
  int i;
  inflate(MILL_BG,big,57600);
  todo=0; p1.set=-1;
  mill_q=mill_phase=0; mill_step=mill_face=-1;
  for(i=0;i<MILL_GROUPS*16;i++){
    int c=MILL_PAL[3*i];
    npal[i]=rgb(c,c,c);
  }
}
static void mill_clock(int32_t dt) {
  int travel, step, face;
  mill_q=hands_on()?0:clampi(mill_q+dt,0,30000);
  mill_phase=(mill_phase+dt)%32000;
  mill_light=mill_q>=2000?0:clampi(2+mood/512+(se.hit>>14),0,7);
  travel=clampi(mill_q-3100,0,8000);
  mill_rx=72+travel/104;
  mill_x=clampi(mill_rx,72,102);
  step=mill_q<3100||travel>=8000?-1:6+(travel/114)%16;
  face=mill_q<3100?-1:travel<3120?step:clampi(5-(travel-3120)/115,0,5);
  if(face>=0 && face!=mill_face) inflate(MILL_SPR_Z+MILL_SPR_AT[face],pa1,496);
  if(step>=0 && step!=mill_step) inflate(MILL_SPR_Z+MILL_SPR_AT[step],pa1+496,496);
  mill_step=step; mill_face=face;
}
static uint32_t mill_sum(int i) {
  uint32_t h=1;
  if(i==1) MIX(h,(mill_phase/250)&7);
  if(i==3||i==4){
    MIX(h,mill_light); MIX(h,mill_q>=2000); MIX(h,mill_q>=2450); MIX(h,mill_q>=2900);
  }
  if(i==4||i==5){ MIX(h,mill_face+1); MIX(h,mill_x); }
  if(i==7||i==8){ MIX(h,mill_phase/125); MIX(h,mill_step+1); MIX(h,mill_rx); }
  return h;
}
static void mill_over(void) {
  static const int8_t sway[8]={0,1,1,2,1,0,-1,-1};
  int x,y;
  for(y=sy;y<sy+STRIP;y++){
    uint16_t *d=sb+(y-sy)*240;
    const uint8_t *row=big+y*240;
    if(y>=24&&y<48){
      int dx=sway[((y>>2)+mill_phase/250)&7];
      for(x=75;x<134;x++) if(row[x]>3) d[x]=npal[row[x+dx]];
    }
    if(y>=88&&y<=115)for(x=44;x<=235;x++){
      int j=row[x],g=j>>4;
      if(g && (j&15)>=3){
        int c=MILL_PAL[j*3];
        int off=mill_q>=2000+(3-g)*450;
        c=off?c/7:c*(216+mill_light*8)/256;
        d[x]=rgb(c,c,c);
      }
    }
    /* Far wall hides the entrance. Rail sits 11 pixels above the deck. */
    if(mill_face>=0&&y>=102&&y<=133){
      int j=y-(mill_x>=89?103:102);
      if(j>=0&&j<31)for(x=mill_x;x<mill_x+16;x++){
        int rail=121+(x-82)/19;
        if(x<82||!pa1[j*16+x-mill_x])continue;
        d[x]=rgb(12,12,12);
        if(y>=rail&&(y<=rail+1||y==rail+5||y==rail+8||x==87||x==94||x==95||x==102||x==110||x==111))
          d[x]=rgb(42,42,42);
      }
    }
    if(y>=178&&y<=210){
      int dx=sway[(mill_phase/125+y*3)&7];
      for(x=43;x<205;x++)d[x]=npal[row[x+dx]];
      if(mill_step>=0&&y>=180&&y<=200)
        for(x=0;x<16;x++)if(pa1[496+(200-y)*24+x])d[mill_rx+x+dx]=rgb(9,9,9);
    }
  }
}
