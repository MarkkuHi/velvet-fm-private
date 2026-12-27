/* SPDX-License-Identifier: GPL-3.0-only */
#include "scene_stage.h"
static int stage_frame, stage_phase, stage_gain;
static uint16_t stage_lut[16];
static void stage_open(void) {
  inflate(STAGE_BG,big,57600);
  todo=0; p1.set=-1; stage_frame=-1; stage_phase=0;
}
static void stage_clock(int32_t dt) {
  int i, fr, warm=(mood+1024)>>7;
  int quiet=clampi(nquiet,0,60000);
  int gain[STAGE_GROUPS]={256,256,quiet>=8000?164:256,
     224+((se.kick>>10)&~15),quiet>=3000?80:224+((se.hit>>10)&~15),
     quiet>=5000?80:224+((se.hit>>10)&~15),256};
  for(i=0;i<STAGE_GROUPS*16;i++){
    const uint8_t *c=STAGE_PAL+i*3;
    int g=i>>4, a=gain[g], t=g==STAGE_G_VELVET?warm-8:0;
    npal[i]=rgb(c[0]*(a+t*10)>>8,c[1]*(a+t*3)>>8,c[2]*(a-t*22)>>8);
  }
  stage_phase=(stage_phase+dt*clampi(G.bpm,40,100))%60000;
  fr=quiet>=8000?-1:quiet>=5000?5:quiet>=3000?0:1+stage_phase/15000;
  if(fr!=stage_frame && fr>=0) inflate(STAGE_SPR_Z+STAGE_SPR_AT[fr],pa1,sizeof pa1);
  stage_frame=fr; stage_gain=quiet>=5000?164:256;
  for(i=1;i<16;i++){
    const uint8_t *c=STAGE_SPR_PAL+i*3;
    stage_lut[i]=rgb(c[0]*stage_gain>>8,c[1]*stage_gain>>8,c[2]*stage_gain>>8);
  }
}
static uint32_t stage_sum(int strip) {
  return touches(strip,65,152)?(uint32_t)(stage_frame+2):0;
}
static void stage_over(void) {
  int x,y;
  if(stage_frame<0)return;
  for(y=sy;y<sy+STRIP;y++) if(y>=65 && y<=152)
    for(x=89;x<129;x++){
      int j=(y-sy)*240+x;
      uint8_t c=pa1[(y-65)*40+x-89];
      if(c && (big[y*240+x]>>4)!=STAGE_G_CHROME)sb[j]=stage_lut[c];
    }
}
