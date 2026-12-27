/* SPDX-License-Identifier: GPL-3.0-only
 * Local redraws for SELECT 0,1,13..20. Included after hands_on(). */
#include "mill.h"
#include "scene_station.h"
#include "scene_lift.h"
#include "scene_diner.h"
#include "scene_falls.h"
#include "scene_room.h"
#include "scene_lighthouse.h"
#include "scene_lawn.h"
#include "scene_pines.h"
#include "scene_pool.h"

static struct {
  int q,t,flow,step,light,temp,face,door[2],lift_tick,needle,river[2],win,oldwin,lamps;
} loc;
static const int8_t loc_wave[16]={0,1,2,3,3,3,2,1,0,-1,-2,-3,-3,-3,-2,-1};
static int lw(int i){return loc_wave[i&15];}
static void places_open(void){
  int i,ng=0;
  const uint8_t *pal=0,*bg=0;
  loc.lamps=loc.river[0]=loc.river[1]=loc.win=loc.oldwin=loc.q=loc.t=loc.flow=loc.step=loc.needle=loc.lift_tick=0;
  loc.door[0]=loc.door[1]=0; loc.face=-1;
  if(nscene==19){mill_open();return;}
#define LOAD_ZONE(n,id) case n: bg=id##_BG; pal=id##_PAL; ng=id##_GROUPS; break
  switch(nscene){
    LOAD_ZONE(0,STATION); LOAD_ZONE(1,LIFT); LOAD_ZONE(13,DINER);
    LOAD_ZONE(14,FALLS); LOAD_ZONE(15,ROOM); LOAD_ZONE(16,LIGHTHOUSE);
    LOAD_ZONE(17,LAWN); LOAD_ZONE(18,PINES); LOAD_ZONE(20,POOL);
    default:return;
  }
#undef LOAD_ZONE
  inflate(bg,big,57600);
  for(i=0;i<ng*16;i++)npal[i]=rgb(pal[i*3],pal[i*3+1],pal[i*3+2]);
  p1.set=-1; todo=0;
  if(nscene==1){
    inflate(LIFT_SPR_Z,pa1,6000);
    for(i=0;i<16;i++){
      const uint8_t *p=LIFT_SPR_PAL+i*3;
      npal[224+i]=rgb(p[0],p[1],p[2]);
    }
  }
  if(nscene==20)inflate(PINES_SPR_Z,pa1,2016);
}
static void places_clock(int32_t dt){
  int q,delta,fr;
  if(nscene==19){mill_clock(dt);return;}
  q=loc.q=hands_on()?0:clampi(loc.q+dt,0,50000);
  loc.t=(loc.t+dt)%64000;
  loc.temp=mood/256; loc.light=clampi(se.hit>>13,0,7);
  loc.step=loc.t/100;
  delta=dt;
  if(nscene==14 || nscene==13){
    if(q>4600)delta=-dt*3/4;
    else if(q>3000)delta=0;
    else if(q>2200)delta=dt*(3000-q)/800;
  }else if(nscene==15)delta=q>3000?0:dt*clampi(G.bpm,40,180)/90;
  loc.flow=(loc.flow+delta+64000)%64000;
  if(nscene==14){
    int w=0,i;
    for(i=0;i<6;i++)if(q>=1350+i*450)w|=1<<i;
    if(q>=6100)w&=~(1<<4);
    loc.oldwin=loc.win;
    loc.win=w*128+(loc.temp+4)*8+loc.light;
    loc.river[(loc.lift_tick++)&1]=loc.flow/75;
  }
  if(nscene==18){
    fr=q<4000?-1:clampi(5-(q-5500)/140,0,5);
    if(fr>=0&&fr!=loc.face)inflate(PINES_SPR_Z+PINES_SPR_AT[fr],pa1,2016);
    loc.face=fr;
  }
  if(nscene==1){
    int goal=clampi((q-2300)/55,0,43);
    int half=(loc.lift_tick++)&1;
    if(!loc.door[0]&&!loc.door[1]){
      loc.lamps=q>=1600;
      loc.needle=clampi((q-1000)/100+2*loc.temp,-10,14);
    }
    loc.door[half]+=clampi(goal-loc.door[half],-3,3);
  }
}
/* Different hashes only for strips with a live effect. */
static uint32_t places_sum(int i){
  uint32_t h=17;
  int moving=0;
  if(nscene==19)return mill_sum(i);
  switch(nscene){
  case 0: moving=touches(i,60,115)||touches(i,178,218);break;
  case 1:
    if(i==0||i==1)MIX(h,loc.needle);
    if(i>=2&&i<=8)MIX(h,loc.door[i<5?0:1]);
    if(i>=2&&i<=4)MIX(h,loc.lamps);
    return h;
  case 13: moving=touches(i,52,149);break;
  case 14: return i>=6?(uint32_t)loc.river[i>=8]:touches(i,52,75)?(uint32_t)loc.win:0;
  case 15: moving=touches(i,43,83)||touches(i,96,147);break;
  case 16: moving=touches(i,36,72)||touches(i,119,132)||touches(i,178,218);break;
  case 17: moving=touches(i,75,91)||touches(i,120,176);break;
  case 18: moving=touches(i,108,196);break;
  case 20: moving=touches(i,84,113)||touches(i,139,201);break;
  }
  if(moving){
    MIX(h,loc.step); MIX(h,loc.temp+4); MIX(h,loc.light);
    MIX(h,loc.q/50); MIX(h,loc.flow/50);
    if(nscene==18) MIX(h,loc.face+1);
    if(nscene==15) MIX(h,loc.flow/40);
  }
  return h;
}
static uint16_t loc_lamp(uint16_t c,int level){
  int cool=loc.temp;
  return mixc(c,cool<0?100:255,196,cool<0?255:116,clampi(level+loc.light,0,16));
}
static void station_row(int y,uint16_t*d){
  int x,q=loc.q;
  if(y<60||y>218||(y>115&&y<178))return;
  for(x=10;x<230;x++){
    int right=x>120,cut=q>=(right?1600:2700);
    int a=d[x],green=(a>>5)&63,red=a>>11;
    if(y<87&&green>18&&(green>=red*2||green>43)){
      if(!right&&q>=2400&&q<2550)cut=1;
      d[x]=cut?mixc(a,4,16,19,26):loc_lamp(a,3+lw(loc.step));
    }else if(y>=101&&y<=115&&red>16&&absi(x-(right?150:91))<=7){
      int dark=right?(q>=3350&&q<5600):q>=3800;
      d[x]=dark?mixc(a,33,13,16,29):loc_lamp(a,2);
    }else if(y>=178&&cut&&green>red*2){  /* fades out at the edges, or the dark shows as a box */
      int k=clampi((y-176)*2,0,17), e=219-y;
      if(e<k)k=e;
      e=(x<120?x-10:230-x)/2; if(e<k)k=e;
      if(q<2700&&x-120<k)k=x-120;  /* the left half still shines */
      d[x]=mixc(a,8,13,22,k);
    }
  }
}
static void lift_row(int y,uint16_t*d){
  int x,z=loc.door[sy<120?0:1];
  if(y>=18&&y<=38){
    if(y<36)for(x=117;x<123;x++)d[x]=d[125];
    x=120+(38-y)*loc.needle/15;
    d[x]=d[x+1]=rgb(28,16,7);
  }
  if(loc.lamps&&y>=50&&y<=100)
    for(x=8;x<232;x++)if(x<44||x>196)d[x]=mixc(d[x],23,13,10,14);
  if(y<60||y>204||!z)return;
  for(x=75;x<165;x++){
    if(x>=120-z&&x<120+z)d[x]=npal[224+pa1[((y-60)*100/145)*60+(x-77)*60/86]];
    else d[x]=npal[big[y*240+x+(x<120?z:-z)]];
  }
}
static void diner_row(int y,uint16_t*d){
  int x;
  if(y>=52&&y<=107)for(x=48;x<225;x+=4){
    int k=(y+89*1000+x*x-(loc.flow/50)*(2+(x%3)))%89;
    if(x!=96&&k<4)d[x]=mixc(d[x],179,220,255,15-k*3);
  }
  if(y>=91&&y<144){
    int dx=(lw(loc.step+y/5)+lw(loc.step/2-y/9))*(144-y)/60;
    for(x=113;x<149;x++)d[x]=npal[big[y*240+x+dx]];
  }
  if(y>=145&&y<=149)for(x=110;x<=142;x++){
    int a=absi(x-126)+absi(y-147)*4;
    if(a<17&&loc.q>=4200&&((a-loc.step)&7)==0)d[x]=mixc(d[x],225,176,120,13);
    else if(a<17)d[x]=loc_lamp(d[x],2);
  }
}
static void falls_row(int y,uint16_t*d){
  int x;
  if(y>=52&&y<=74)for(x=82;x<=99;x++){
    int right=x>92,j=(y-52)/8;
    if((right?x>=96:x<=88&&x>=83)&&(y-52)%8>=right&&(y-52)%8<5+right&&((d[x]>>5)&63)>18){
      int off=loc.q>=1350+(3*right+j)*450;
      if(right&&j==1&&loc.q>=6100)off=0;
      d[x]=off?mixc(d[x],25,12,24,29):loc_lamp(d[x],7);
    }
  }
  if(y<144)return;
  for(x=130;x<240;x++)if((d[x]>>11)>8){
    int h=y-144,u=x+h/(x<178?5:x<211?11:25);
    int k=(8192+h*256/(100+h)-loc.river[y>=192]*(2+u%2)+u*11);
    int a=lw(k/2)+lw(k/4+u);
    d[x]=a>0?mixc(d[x],255,244,227,a*2):mixc(d[x],70,48,75,-a*2);
  }
}
static void room_row(int y,uint16_t*d){
  int x,q=loc.q;
  if(y>=43&&y<=83)for(x=75;x<135;x++)if((d[x]>>11)>23)
    d[x]=mixc(loc_lamp(d[x],1),114,54,10,(q>2000?5:1)+lw(loc.step/2)/2);
  if(y<96||y>=148)return;
  for(x=153;x<213;x++){
    int u=x-153,v=y-96,l=0;
    uint16_t a=d[x];
    if((a&31)<=(a>>11)+1)continue;
    if((q>=6000&&q<6900)||(q>=13900&&q<14000))
      l=36+(int)(hash((uint32_t)(loc.step*9029+x*57+y))%168);
    else if(q>=6900){
      int xx=u*4,yy=v*240/52;
      a=npal[big[yy*240+xx]];
      l=19+(a>>11)*3+((a>>5)&63)*2+(a&31);
      if(q>=14000){
        int dx=xx-68,dy=yy-91;
        if(dx*dx*4+dy*dy*3<860||
          (yy>105&&yy<171&&absi(xx-66)<(yy<118?13+(yy-106)*2:35-(yy-118)/4))||
          (yy>154&&yy<209&&(absi(xx-102-(yy-154)/3)<11||absi(xx-76-(yy-154)/4)<10)))l=6;
      }
    }else{
      /* A miniature road receding toward the TV horizon. */
      int h=v-23,dist=absi(u-30);
      if(h<=0)l=(h<-7-(int)(hash((uint32_t)u)&7))?96-v:26;
      else{
        int lane=h*9/10;
        l=dist<=lane?78-h:24;
        if(dist==lane||(dist<=h/14&&((1024/(h+2)+loc.flow/40)&31)<14))l=210;
      }
    }
    if(v&1)l=l*7/8;
    d[x]=rgb(l*7/10,l,l*6/5+14);
  }
}
static void lighthouse_row(int y,uint16_t*d){
  int x,q=loc.q,s=lw(loc.step/2);
  if(y>=36&&y<=72)for(x=0;x<240;x++){
    int dist=absi(x-89),w=3+dist/10;
    if(dist<12&&y>=46&&y<=61&&(d[x]>>11)>11)
      d[x]=q>=1600?mixc(d[x],6,12,23,26):loc_lamp(d[x],3);
    if(q<1600&&dist>11&&(x-89)*s>0&&absi(y-54)<w)
      d[x]=mixc(d[x],166,195,220,absi(s)*4*(w-absi(y-54))/w);
  }
  if(y>=119&&y<132)for(x=33;x<78;x++)if((d[x]>>11)>14&&q>=3000+((x-32)/5)*350)
    d[x]=mixc(d[x],10,19,30,26);
  if(y>=178&&y<=218)for(x=128;x<236;x++)if((d[x]&31)>8)
    d[x]=npal[big[y*240+x+lw(loc.step+y*3)]];
}
static void lawn_row(int y,uint16_t*d){
  int x,i,q=loc.q;
  if(y>=75&&y<=91&&q>=3700&&y!=83)for(x=139;x<148;x++){
    int a=x-143,b=y-82;
    d[x]=(q>=5600&&(a*a*2+b*b<16||y>=85))?rgb(21,12,21):rgb(255,195,107);
  }
  if(y<120||y>175||q>=2450)return;
  for(i=0;i<120;i++){
    int u=(i*47+loc.step*15)%128;
    int h=69*u/128-35*u*u/16384+((i%7)-3)*u/128;
    if(y!=175-h)continue;
    x=158+(i&1?1:-1)*u*(51+i%12+lw(loc.step/2)*2)/128;
    d[x]=loc_lamp(rgb(178+i%68,186+i%56,202+i%42),2);
  }
}
static void pines_row(int y,uint16_t*d){
  int x;
  if(y>=108&&y<132)for(x=18;x<221;x++){
    int z=absi(y-119-lw(x/12+loc.step/3));
    if(z<6)d[x]=mixc(d[x],100,143,214,(6-z)*(3+lw(x/13-loc.step/4))/5);
  }
  if(y>=142&&y<=160)for(x=95;x<=125;x++)if((d[x]>>11)>11)
    d[x]=loc.q>=2100?mixc(d[x],10,12,20,28):loc_lamp(d[x],6);
  if(loc.face>=0&&y>=134&&y<=196)for(x=110;x<142;x++){
    int j=pa1[(y-134)*32+x-110];
    if(j){
      int l=PINES_SPR_PAL[j*3];
      d[x]=rgb(l/3,l*2/5,l/2);
    }
  }
}
static void pool_row(int y,uint16_t*d){
  int x,q=loc.q;
  if(y>=84&&y<114)for(x=0;x<240;x++)if((d[x]>>11)>10)
    d[x]=q>=1300+(x/5)*50?mixc(d[x],26,10,19,26):loc_lamp(d[x],2);
  if(y<139||y>201)return;
  for(x=3;x<157;x++){
    int dx=lw(loc.step+y*3)/2+lw(y+loc.step/2)/2;
    int u=x-90+dx;
    if((d[x]&31)<8&&((d[x]>>5)&63)<20)continue;
    d[x]=npal[big[y*240+x+dx]];
    if(q>=3700&&y>=142&&y<=182&&u>=0&&u<21&&pa1[(182-y)*3/2*32+u*3/2])
      d[x]=mixc(d[x],3,9,23,27);
  }
}
static void places_over(void){
  int y;
  if(nscene==19){mill_over();return;}
  for(y=sy;y<sy+STRIP;y++){
    uint16_t*d=sb+(y-sy)*240;
    switch(nscene){
      case 0:station_row(y,d);break;
      case 1:lift_row(y,d);break;
      case 13:diner_row(y,d);break;
      case 14:falls_row(y,d);break;
      case 15:room_row(y,d);break;
      case 16:lighthouse_row(y,d);break;
      case 17:lawn_row(y,d);break;
      case 18:pines_row(y,d);break;
      case 20:pool_row(y,d);break;
    }
  }
}
