/* SPDX-License-Identifier: GPL-3.0-only
   Eight scenes. big holds one decoded plate; no second frame buffer. */
#include "scene_ben.h"
#include "scene_dorothy.h"
#include "scene_double_r.h"
#include "scene_red_room.h"
#include "scene_henry.h"
#include "scene_gordon.h"
#include "scene_alvin.h"
#include "scene_frank.h"
#include "scene_vacant.h"
enum { C_BEN=5,C_DOR,C_PIE,C_ROOM,C_HENRY,C_COLE,C_ALVIN,C_FRANK };
typedef struct {const uint8_t *bg,*pal;} cine_plate;
#define C_PLATE(id) {id##_BG,id##_PAL}
static const cine_plate cine_plates[]={
 C_PLATE(BEN),C_PLATE(DOROTHY),C_PLATE(DOUBLE_R),C_PLATE(RED_ROOM),
 C_PLATE(HENRY),C_PLATE(GORDON),C_PLATE(ALVIN),C_PLATE(FRANK),C_PLATE(VACANT)
};
static struct {
 int elapsed,quiet,beat,voice,note,age,level,blink,eyes,jaw,sway,plate,black,road,wave,breath;
 uint32_t last;
} film;
static void cine_load(int id){
 inflate(cine_plates[id].bg,big,57600);
 film.plate=id; todo=0; p1.set=-1;
}
static void cine_open(void){
 film.elapsed=film.quiet=film.beat=film.voice=film.note=film.level=film.road=film.black=0;
 film.jaw=0;film.age=500;film.last=melody_step;
 cine_load(nscene-5);
}
/* Close eyelids in horizontal bands. Swap only with the shutter closed. */
static void cine_cut(int goal,int dt){
 int step=clampi(dt,1,80);
 if(film.plate!=goal){
  film.black=clampi(film.black+step,0,420);
  if(film.black==420)cine_load(goal);
 }else film.black=clampi(film.black-step,0,420);
}
static void cine_clock(int32_t dt){
 int held=hands_on(),i;
 film.elapsed=(film.elapsed+dt)%120000;
 film.quiet=held?0:clampi(film.quiet+dt,0,30000);
 int q=film.quiet,u=film.elapsed,tempo=clampi(G.bpm,40,100);
 uint32_t m=melody_step;
 if(held && film.last!=m){film.age=0;film.note=ev_key;film.voice=0;}
 film.last=m;film.age=clampi(film.age+dt,0,2000);
 if(q<2600)film.voice=(film.voice+dt*(tempo+film.note%9))%60000;
 if(!q){
  film.beat=(film.beat+dt*tempo)%60000;
  film.road=(film.road+dt*tempo)%480000;
 }
 film.level=q?0:clampi((se.hit+se.kick/2)>>13,0,8);
 film.breath=(wob((uint32_t)u,1150000)+32768)>>13;
 int t=u%3970;
 film.blink=q<2600 && t>=2120 && t<2320 ? 1+(t>2160 && t<2270):0;
 film.eyes=clampi((q-2900)/140,0,6);
 int phase=film.voice/5000;
 static const uint8_t phrase[]={2,4,5,4,3,2,1,0,1,3,2,1};
 int target=q>2500?0:clampi(phrase[phase]+(film.age<150?2:0)-(q>1600?1:0),0,6);
 if(nscene==C_DOR)target=q>2700?0:clampi(2+phrase[phase]*2/3+(film.age<240),0,6);
 film.jaw+=clampi(target-film.jaw,-1,1);
 film.sway=q>2500?0:(film.breath-3)/2;
 film.wave=q<650?0:q<4300?(wob((uint32_t)(q-650),3780000)*5>>15):0;
 if(nscene==C_FRANK && q>2300)film.breath=clampi(7-(q-2300)/165,0,7);
 if(nscene==C_ROOM) cine_cut(q>=5400?8:3,dt);
 const uint8_t *pal=cine_plates[film.plate].pal;
 for(i=0;i<64;i++){
  const uint8_t *p=pal+3*i;
  int r=p[0],g=p[1],b=p[2];
  if(nscene==C_HENRY)r=g=b=(r+g+b)/3;
  npal[i]=rgb(r,g,b);
 }
 if(nscene==C_PIE && q<6000){
  for(int j=0;j<44;j++){
   int phase=wob((uint32_t)(u+35*j),2350000);
   int cx=177+(phase*(j+10)>>17);
   int gain=(44-j)*(q?6000-q:6000)/11000;
   op(O_DOT,cx,115-j,2,gain,0xF9E7C8);
   op(O_DOT,cx+8-(phase>>13),115-j,1,gain/2,0xFFFFFF);
  }
 }
 if(nscene==C_ROOM && !film.black){
  halo(150,44,19,0xffad6b, q>2500?16:55+film.level*13);
  if(q>2100 && q<5100)halo(208,79,18,0x699eff,90);
 }
 if(nscene==C_BEN)halo(128,133,26,0xffbf79,q>3200?24:60+film.level*12);
 if(nscene==C_DOR)halo(158,190,10,0x97beff,22+film.level*9);
 if(nscene==C_COLE){
  halo(63,143,8,0x7dbaff,film.level*22);
  if(q>=2500&&q<5000)halo(63,143,9,0x78afff,(q/290)%2?124:12);
 }
}
static uint32_t cine_sum(int strip){
 uint32_t h=17;
 int y=strip*24;
 if(nscene==C_ROOM){
  MIX(h,film.plate);
  int dist=y<120?y:216-y;
  MIX(h,clampi(film.black*120/420-dist,0,24));
 }
 switch(nscene){
 case C_BEN:case C_DOR:
  if(touches(strip,47,131)){
   MIX(h,film.sway);MIX(h,film.blink);MIX(h,film.eyes);MIX(h,film.jaw);MIX(h,film.level);MIX(h,mood/256);
  } break;
 case C_PIE:
  if(touches(strip,111,125))MIX(h,film.level);
  if(touches(strip,160,197))MIX(h,film.quiet>=4000);
  break;
 case C_ROOM:if(touches(strip,13,91))MIX(h,film.breath);break;
 case C_HENRY:if(touches(strip,63,131)){
   MIX(h,film.elapsed/65);MIX(h,film.breath);MIX(h,film.blink);MIX(h,film.eyes);MIX(h,film.level);
  }break;
 case C_COLE:if(touches(strip,122,167))MIX(h,film.breath);break;
 case C_FRANK:if(touches(strip,86,183)){MIX(h,film.breath);MIX(h,film.level);}break;
 case C_ALVIN:if(touches(strip,80,113))MIX(h,film.wave);
  if(touches(strip,146,224)){MIX(h,film.road/2000);MIX(h,film.beat/3750);}break;
 }
 return h;
}
static uint16_t cine_pixel(int x,int y){return npal[big[y*240+x]];}
static void cine_eye(uint16_t *d,int y,int x,int cy,int w,int open,int mono,int look){
 int dy=y-cy;
 if(absi(dy)>5)return;
 for(int u=-w;u<=w;u++){
  int h=open*(w*w-u*u)/(w*w);
  int v=dy+(u*u*2/(w*w));
  int pupil=absi(u-look);
  if(v>1||v< -h-1)continue;
  if(v<=-h||v==1)d[x+u]=mono?rgb(17,17,17):rgb(45,17,23);
  else if(pupil<3)d[x+u]=v==-h+1&&u==look-1?rgb(236,232,224):rgb(19,15,14);
  else d[x+u]=mono?rgb(158,158,158):rgb(199,141,104);
 }
}
/* Local facial features are drawn on the native pixel grid. */
/* Each column follows the actual lip edge on its own plate.
   Ben opens from a closed mouth; Dorothy narrows a sustained vowel. */
static uint16_t cine_ben_lip(int x,int y,int jaw){
 static const uint8_t seam[]={119,118,118,117,116,115,114,114,114,114,114,114,113,113,112,112,112,112,112,112,112,112,112,112,112,112,112,112,112};
 if(!jaw||x<97||x>125||y<110||y>122)return cine_pixel(x,y);
 int u=x-111,v=y-seam[x-97];
 int gap=((196-u*u)*jaw+117)/235;
 if(v<0||!gap)return cine_pixel(x,y);
 if(v<gap){
  if(v==gap-1&&gap>=3)return rgb(86,34,24);
  return rgb(46,15,12);
 }
 int shift=clampi(122-y,0,4)*gap/4;
 return cine_pixel(x,y-shift);
}
static uint16_t cine_dor_lip(int x,int y,int jaw){
 static const uint8_t upper[]={90,90,90,89,89,89,89,89,90,90,90,91,91,92,92,93,94,95,96};
 static const uint8_t lower[]={91,92,92,92,93,93,93,93,94,94,95,95,95,96,96,97,98,98,98};
 if(x<131||x>149||y<82||y>109)return cine_pixel(x,y);
 int i=x-131,a=upper[i],b=lower[i],gap=b-a;
 int close=(gap*(6-jaw)+3)/6;
 int top=a+close/3,bot=b-(close-close/3),row=y;
 if(!jaw && y>=a-2 && y<top && x>=137 && x<=146)return rgb(169,33,19);
 if(y<top)row-=clampi(y-82,0,5)*(top-a)/5;
 else if(y>bot)row+=clampi(109-y,0,7)*(b-bot)/7;
 else if(bot==top)return rgb(94,13,16);
 else row=a+(y-top)*gap/(bot-top);
 return cine_pixel(x,row);
}
static void cine_portrait(uint16_t *d,int y){
 int dor=nscene==C_DOR,cx=dor?141:111;
 if(y<47||y>131)return;
 int dx=film.sway*clampi(42-absi(y-86),0,24)/24;
 int col=mood/256;
 for(int x=59;x<188;x++){
  int f=clampi(55-absi(x-cx),0,12);
  int k=clampi(42-absi(y-89),0,14)*f;
  int sx=x-dx*f/12;
  uint16_t c=dor?cine_dor_lip(sx,y,film.jaw):cine_ben_lip(sx,y,film.jaw);
  if(k && film.level)c=addc(c,dor?60:180,80,dor?210:48,k*film.level/48);
  if(col && k)c=mixc(c,col>0?239:33,66,col>0?26:166,absi(col)*k/140);
  d[x]=c;
 }
}
/* Mask, glass and fingers share one motion. Condensation stays inside the rim. */
static void cine_frank(uint16_t *d,int y){
 if(y<86||y>183)return;
 int b=film.breath;
 for(int x=115;x<230;x++){
  int weight=clampi(48-absi(y-134),0,20)*clampi(57-absi(x-172),0,18);
  int shift=((b-3)*weight)/625;
  uint16_t c=cine_pixel(x,y+shift);
  int dx=x-154,dy=y+shift-120;
  int f=clampi(410-dx*dx-(dy*dy)/2,0,400);
  if(f>0 && (x<165||y<121) && (y<134 || x<150))
    c=mixc(c,177,200,215,(f*b)/190);
  if(film.level && x>138&&x<181&&y<111)
    c=addc(c,82,123,218,film.level*weight/28);
  d[x]=c;
 }
}
static void cine_pie(uint16_t *d,int y){
 if(y>=111&&y<126&&film.level){
  int w=7+film.level*2;
  for(int x=-w;x<=w;x++){
   int a=x*x*5/(w*w)+(y-116)*(y-116);
   if(a==4||a==5)d[x+178]=mixc(d[x+178],255,194,124,11);
  }
 }
 if(film.quiet>=4000 && y>=160 && y<197){
  /* Scalloped edge of the remaining crust, filling and crumbs. */
  int start=99+absi(y-172)/3+(y%5==1);
  if(y>=163&&y<=197){
   for(int x=start;x<129;x++){
    int edge=x-start;
    if(edge==0 && y<187)d[x]=y<170?rgb(190,92,34):rgb(82,12,16);
    else if(edge<4 && y<188)d[x]=rgb(166,99,70);
    else if(x<118||y<190)d[x]=rgb(247,205,170);
   }
   if(y==178||y==179||y==185)for(int x=108;x<=110;x++)d[x]=rgb(151,47,19);
   if(y==190||y==191)d[114]=rgb(174,77,32);
  }
 }
}
static void cine_henry(uint16_t *d,int y){
 if(y<63||y>131)return;
 int u=film.breath-4;
 for(int x=0;x<240;x++){
  if(x>77&&x<167)continue;
  int p=clampi(absi(x-120)-54,0,12)*clampi(34-absi(y-97),0,12);
  d[x]=cine_pixel(clampi(x+u*p/65,0,239),y+u*p/112);
  int g=(d[x]>>11)*8+film.level*p/42;
  for(int j=0;j<3;j++){int h=(film.elapsed/65+j*34+(x>120?17:0))%90;int r=absi(y-148+h)+absi(x-(x>120?207:33)-u*2);g+=clampi(19-r,0,19)*clampi(45-absi(h-45),0,18)/16;}
  d[x]=rgb(g,g,g);
 }
 int eye=film.blink?0:3+film.eyes/3;
 cine_eye(d,y,97,109,7,eye,1,-film.eyes/3);
 cine_eye(d,y,132,105,7,eye,1,-film.eyes/3);
}
static void cine_alvin(uint16_t *d,int y){
 int w=film.wave;
 if(w && y>=80 && y<=102){
  for(int x=137;x<=164;x++){
   if(x>=144 && x<=157 && y<=94)d[x]=cine_pixel(140,y);
  }
  for(int x=144;x<=157;x++){
   int shift=w*clampi(97-y,0,12)/12;
   uint16_t c=cine_pixel(x,y);
   if(y<=94 && (c>>11)>(c&31))d[x+shift]=c;
  }
 }
 if(y>=181&&y<=222){
  int r=film.road/2000;
  for(int x=0;x<240;x++)d[x]=cine_pixel((x+r)%240,y);
 }
 if(y>=146&&y<=177){
  static const int wheels[3][3]={{51,159,9},{159,163,7},{219,166,5}};
  for(int j=0;j<3;j++){
   int r=wheels[j][2],cy=wheels[j][1];
   uint32_t a=(uint32_t)(film.beat/3750)*(0x10000000u+(uint32_t)j*0x08000000u);
   int dx=sinq(a)*r>>15,dy=sinq(a+0x40000000u)*r>>15;
   if(absi(y-cy-dy)<2)d[wheels[j][0]+dx]=rgb(247,181,99);
  }
 }
}
static void cine_over(void){
 for(int y=sy;y<sy+STRIP;y++){
  uint16_t *d=sb+(y-sy)*240;
  if(film.black && (y<film.black*120/420||y>=240-film.black*120/420)){
   for(int x=0;x<240;x++)d[x]=0;
   continue;
  }
  switch(nscene){
   case C_BEN:case C_DOR:cine_portrait(d,y);break;
   case C_PIE:cine_pie(d,y);break;
   case C_ROOM:
    if(y>=13&&y<92){
     int v=clampi(41-absi(y-53),0,16)*(film.breath-4)/28;
     for(int x=0;x<240;x++)if(x<38||x>221)d[x]=cine_pixel(clampi(x+v,0,239),y);
    }break;
   case C_ALVIN:cine_alvin(d,y);break;
   case C_HENRY:cine_henry(d,y);break;
   case C_FRANK:cine_frank(d,y);break;
   case C_COLE:
    if(y>=122 && y<=167){
     int k=clampi(23-absi(y-144),0,12)*film.breath;
     for(int x=42;x<82;x++){
      int f=k*clampi(20-absi(x-62),0,12)/12;
      if(f)d[x]=addc(d[x],100,74,63,f/3);
     }
    }
    break;
  }
 }
}
