#include "morrow.h"
#include <string.h>
#include <math.h>

namespace {
constexpr auto ink=rgb565(15,10,29), fur=rgb565(34,26,52), shade=rgb565(26,19,41),
  velvet=rgb565(64,46,87), rim=rgb565(128,101,154), rose=rgb565(250,128,157),
  gold=rgb565(255,195,98), butter=rgb565(255,236,163), cream=rgb565(255,249,228),
  jade=rgb565(73,221,184), red=rgb565(206,43,69), wine=rgb565(126,21,60);
void sparkle(Canvas& c,int x,int y,int r,uint16_t color) {
  c.drawFastHLine(x-r,y,r*2+1,color); c.drawFastVLine(x,y-r,r*2+1,color);
  if(r>=3)c.fillRect(x-1,y-1,3,3,color);
  c.drawPixel(x,y,cream);
}
void heart(Canvas& c,int x,int y,int r,uint16_t color) {
  c.fillCircle(x-r+1,y,r,color); c.fillCircle(x+r-1,y,r,color);
  c.fillTriangle(x-r*2+1,y+1,x+r*2-1,y+1,x,y+r*2+1,color);
  c.drawFastHLine(x-r,y-r+1,r,cream);
}
void bloom(Canvas& c,int x,int y,uint16_t color) {
  for(int s=-1;s<=1;s+=2) {
    c.fillCircle(x+3*s,y,2,color); c.fillCircle(x,y+3*s,2,color);
  }
  c.fillCircle(x,y,2,gold); c.drawPixel(x,y,butter);
}
void eye(Canvas& c,int x,int y,int s,bool closed,bool sad,bool haunted,int gaze) {
  const uint16_t light=haunted?rgb565(255,169,66):rgb565(152,255,225);
  const uint16_t iris=haunted?red:rgb565(29,162,165);
  c.fillEllipse(x+7*s,y+11,5,2,rgb565(136,67,103));
  for (int k=-1;k<=1;k++) c.drawLine(x+7*s+k*3,y+10,x+6*s+k*3,y+12,rose);
  if(closed) {
    c.fillEllipse(x,y,9,4,light); c.fillEllipse(x,y-2,10,4,shade);
    return;
  }
  c.fillEllipse(x,y,11,12,ink);
  c.fillEllipse(x,y+1,9,10,iris);
  c.fillEllipse(x,y+2,8,9,light);
  c.fillEllipse(x+gaze,y-1,5,8,ink);
  c.fillEllipse(x+gaze,y+3,4,3,velvet);
  c.fillCircle(x-3+gaze,y-4,3,cream);
  c.fillCircle(x+4,y+3,1,cream);
  c.drawLine(x+s*7,y-7,x+s*12,y-8,ink);
  c.drawLine(x+s*7,y-6,x+s*11,y-6,ink);
  if(sad)c.drawLine(x-s*5,y-14,x+s*3,y-11,rim);
}
}

// Morrow's head, shoulders, paws and feet share local anchors across outfits.
void drawMorrow(Canvas& c,int x,int y,const char* costume,const char* animation,
                PetMood mood,WeatherKind weather,bool sleeping,uint32_t ms,
                PetAction action,int reactionMs,bool reduced) {
  if(!c.intersects(y-68,y+66))return;
  auto wears=[&](const char* v){return !strcmp(costume,v);};
  auto acts=[&](const char* v){return !strcmp(animation,v);};
  bool spooky=acts("halloween"), santa=wears("christmas"), eve=wears("eve");
  bool clover=wears("patrick"), bunny=wears("easter"), veil=wears("halloween");
  bool bow=wears("valentines")||wears("anniversary")||wears("ribbon");
  bool newYear=wears("newyear"), scarf=wears("stephens");
  bool crown=wears("birthday")||wears("custom")||wears("crown");
  bool reacting=reactionMs>=0 && reactionMs<1450;
  bool flinch=weather==WeatherKind::Storm && ms%8300<230;
  int phase=ms%5600;
  bool nap=acts("stephens") && phase>2200;
  bool stretch=acts("newyear") && phase<1900;
  bool closed=!reacting && (sleeping||nap||flinch||stretch||(!spooky && ms%4350<155));
  if(reduced)closed=sleeping&&!reacting;
  float wave=sinf(ms*.0033f);
  int tilt=spooky?(phase<2800?0:int(5*sinf((phase-2800)*.00112f))):
           acts("eve")?int(3*wave):0;
  int leap=0;
  if(acts("easter")&&phase<1200)leap=int(10*sinf(phase*.00262f));
  if(acts("patrick"))leap=int(6*fabsf(sinf(ms*.008f)));
  if(reacting && !reduced)leap=int(7*fabsf(sinf(reactionMs*.0065f)));
  c.fillEllipse(x,y+59,37,5,rgb565(36,28,48));
  c.fillEllipse(x,y+59,26,3,ink);
  if(acts("picnic"))x+=int(6*wave);
  if(acts("patrick"))x+=int(4*sinf(ms*.008f));
  y+= (flinch?3:0)-leap+(nap?3:0);
  int bob=spooky?0:int(2*wave);
  int flap=spooky?0:int(4*sinf(ms*.005f));
  const uint16_t cloth=santa?red:eve?rgb565(55,80,155):clover?rgb565(20,144,90):
    newYear?rgb565(196,123,54):bunny?rgb565(173,135,205):veil?shade:rgb565(57,56,94);
  const uint16_t dark=mixColor(cloth,ink,120);
  // Scalloped, spotted luna-moth wings and little boots.
  for(int s=-1;s<=1;s+=2) {
    int a=x+s*36, b=y+22+flap;
    c.fillEllipse(a,b,18,16,ink); c.fillEllipse(a,b,16,14,velvet);
    c.fillTriangle(a-s*12,b,a+s*17,b-4,a+s*17,b-18,ink);
    c.fillTriangle(a-s*8,b,a+s*15,b-3,a+s*15,b-15,velvet);
    c.drawLine(a+s*15,b-15,a+s*12,b+3,rim);
    c.fillEllipse(a-s*6,b+13,13,12,ink);c.fillEllipse(a-s*6,b+12,11,10,velvet);
    c.fillTriangle(a-s*7,b+19,a+s*3,b+13,a+s*1,b+27,ink);
    c.drawLine(a-s*14,b+6,a+s*6,b+10,rim);
    c.fillCircle(a+s*5,b-2,6,rim); c.fillCircle(a+s*5,b-2,5,ink);
    c.fillCircle(a+s*5,b-2,3,veil?rose:gold); c.fillCircle(a+s*6,b-3,2,ink);
    c.drawPixel(a+s*4,b-4,cream);
    for(int k=0;k<4;k++)c.fillCircle(a+s*(12-k*3),b+4+k,1,k%2?rose:butter);
    c.fillCircle(a,b+15,2,rim);
    int foot=y+54-(acts("patrick") && (flap>0)==(s>0)?5:0);
    c.fillEllipse(x+s*13,foot,10,6,ink); c.fillEllipse(x+s*14,foot,7,4,velvet);
    c.drawFastHLine(x+s*14-3,foot-2,5,rim);
  }
  c.fillRoundRect(x-25,y+9,51,46,17,ink);
  c.fillRoundRect(x-23,y+9,47,44,15,dark);
  c.fillRoundRect(x-20,y+10,41,40,13,cloth);
  c.fillEllipse(x,y+34,14,16,dark);
  for(int s=-1;s<=1;s+=2) {
    c.fillTriangle(x+s*17,y+18,x+s*29,y+51,x+s*5,y+46,ink);
    c.fillTriangle(x+s*16,y+19,x+s*26,y+48,x+s*5,y+45,cloth);
    for(int i=0;i<4;i++)c.drawLine(x+s*(7+4*i),y+46+i,x+s*(9+4*i),y+44+i,gold);
    int paw=stretch?y+4:y+33+(s>0?bob:-bob);
    c.fillCircle(x+s*21,paw,7,ink); c.fillCircle(x+s*21,paw-1,5,velvet);
    c.drawFastHLine(x+s*21-2,paw-4,4,rim);
  }
  if(santa||eve) {
    for(int i=-2;i<=2;i++)sparkle(c,x+i*7,y+39-abs(i)*2,(i%2)?1:2,cream);
    if(santa)c.fillRoundRect(x-20,y+46,41,4,2,cream);
  } else {
    for(int i=0;i<3;i++)c.fillCircle(x,y+34+i*6,1,gold);
  }
  c.fillRoundRect(x-24,y+17,49,12,5,ink);
  c.fillRoundRect(x-23,y+18,47,9,4,scarf||santa?red:clover?jade:velvet);
  if(scarf) {
    c.fillRoundRect(x+6,y+23,11,25,2,red);
    for(int i=0;i<3;i++)c.drawFastHLine(x+6,y+29+i*6,11,butter);
    for(int i=0;i<4;i++)c.drawFastVLine(x+7+i*3,y+48,4,cream);
  }
  if(bow) {
    for(int s=-1;s<=1;s+=2) {
      c.fillTriangle(x,y+26,x+s*17,y+19,x+s*15,y+35,wine);
      c.fillTriangle(x,y+25,x+s*16,y+19,x+s*12,y+31,red);
      c.drawLine(x+s*5,y+25,x+s*12,y+22,rose);
    }
  }
  c.fillCircle(x,y+26,6,ink);c.fillCircle(x,y+26,5,gold);
  if(clover) {
    for(int i=-1;i<=1;i++)c.fillCircle(x+i*3,y+25-(i==0?3:0),3,cloth);
    c.drawLine(x,y+26,x+2,y+30,cloth);
  }else{
    c.fillCircle(x+2,y+24,4,dark);sparkle(c,x+2,y+24,2,cream);
  }
  int h=y-4+bob-(stretch?4:0), u=x-tilt;
  for(int s=-1;s<=1;s+=2) {
    int t=h+s*tilt*2;
    if(veil) {
      c.fillTriangle(u+s*16,h-25,u+s*43,t+30,u+s*28,t+16,ink);
      for(int i=0;i<5;i++)c.drawLine(u+s*(24+i),t-15,u+s*(31+i*3),t+20+i%3*4,rim);
    }
    // Tufted ears with a warm reflected edge.
    c.fillTriangle(u+s*33,t+3,u+s*36,t-36,u+s*6,h-17,ink);
    c.fillTriangle(u+s*30,t-4,u+s*34,t-32,u+s*10,h-17,rim);
    c.fillTriangle(u+s*30,t-7,u+s*32,t-27,u+s*15,h-16,velvet);
    c.fillTriangle(u+s*29,t-10,u+s*30,t-23,u+s*21,h-16,rgb565(193,104,144));
    if(!bunny && !santa && !wears("nye")) {
      int a=u+s*(20+flap/2);
      c.drawLine(u+s*9,h-18,a,t-40,ink); c.drawLine(u+s*10,h-18,a+s,t-40,ink);
      for(int j=0;j<3;j++)c.drawLine(a-s*j*2,t-39+j*4,a+s*(4-j*2),t-41+j*4,ink);
      c.fillCircle(a,t-41,4,ink);c.fillCircle(a,t-41,2,veil?red:butter);
    }
    if(bunny) {
      c.fillEllipse(u+s*14,t-35,9,22,ink);
      c.fillEllipse(u+s*14,t-35,7,20,cream);
      c.fillEllipse(u+s*14,t-36,4,15,rose);
    }
  }
  c.fillEllipse(u,h,36,26,ink); c.fillEllipse(u,h-1,34,24,bunny?cream:rim);
  c.fillEllipse(u,h+1,bunny?30:33,bunny?20:23,fur);
  c.fillEllipse(u,h+3,30,20,shade);
  for(int s=-1;s<=1;s+=2) {
    int t=h+s*tilt;
    if(!bunny) {
      c.fillTriangle(u+s*27,t-6,u+s*39,t+7,u+s*26,t+9,ink);
      c.fillTriangle(u+s*26,t,u+s*36,t+13,u+s*17,t+17,ink);
      c.fillTriangle(u+s*25,t-4,u+s*36,t+6,u+s*23,t+9,fur);
      c.fillTriangle(u+s*24,t,u+s*33,t+12,u+s*17,t+16,fur);
    }
    eye(c,u+s*14,t+1,s,closed,mood==PetMood::Lonely||mood==PetMood::Grumpy,veil,
        acts("picnic")?2:reacting?0:flap/3);
  }
  c.fillCircle(u,h-15,4,gold); c.fillCircle(u+2,h-17,4,fur);
  c.fillTriangle(u-2,h+6,u+2,h+6,u,h+8,rose);
  if(reacting||mood==PetMood::Happy) {
    c.fillEllipse(u,h+12,4,3,rose);
    c.fillTriangle(u-4,h+10,u-1,h+10,u-2,h+13,cream);
  } else if(mood==PetMood::Hungry||mood==PetMood::Grumpy||mood==PetMood::Lonely) {
    c.drawLine(u-3,h+12,u,h+10,rose); c.drawLine(u,h+10,u+3,h+12,rose);
  } else for(int s=-1;s<=1;s+=2) {
    c.drawLine(u,h+9,u+2*s,h+11,rose); c.drawLine(u+2*s,h+11,u+4*s,h+9,rose);
  }
  if(santa||eve||wears("nye")) {
    bool party=wears("nye");
    int point=party?u+3:u+13;
    uint16_t hat=party?rgb565(155,76,151):cloth;
    c.fillTriangle(u-27,h-20,u+23,h-20,point,h-51,ink);
    c.fillTriangle(u-24,h-21,u+22,h-21,point,h-49,hat);
    if(!party) {
      c.fillTriangle(point-3,h-49,point+9,h-44,u+31,h-29,hat);
      c.fillTriangle(point,h-47,u+31,h-29,u+15,h-32,hat);
      c.fillCircle(u+30,h-29,7,ink); c.fillCircle(u+30,h-29,6,cream);
      c.fillRoundRect(u-28,h-26,54,10,5,ink); c.fillRoundRect(u-27,h-25,52,8,4,cream);
      for(int i=0;i<6;i++)c.fillCircle(u-22+i*8,h-21,4,cream);
    }else{
      c.fillCircle(point,h-50,5,gold);
      c.fillRoundRect(u-26,h-23,50,5,2,butter);
    }
    if(!santa)for(int i=0;i<3;i++)sparkle(c,u+i*8-6,h-30-i*5,2,butter);
    else c.drawLine(u-10,h-29,u+9,h-44,rose);
  } else if(wears("picnic")) {
    for(int j=-3;j<=3;j++)bloom(c,u+j*8,h-24+abs(j)*2,j%2?rose:cream);
  } else if(crown) {
    for(int k=-1;k<=1;k++) {
      c.fillTriangle(u+k*12-7,h-21,u+k*12+7,h-21,u+k*16,h-40+abs(k)*5,gold);
      c.fillCircle(u+k*16,h-40+abs(k)*5,2,cream);
    }
    c.fillRect(u-19,h-25,39,6,gold);c.drawFastHLine(u-19,h-20,39,butter);
    c.fillCircle(u,h-24,3,red);
  }
  if(acts("christmas")) {
    int lift=phase<1800?phase/120:phase<3200?15:0;
    c.fillRect(x-12,y+38,25,18,wine);c.fillRect(x-11,y+38,23,16,red);
    c.fillRect(x-2,y+38,5,17,gold);
    if(lift>8)sparkle(c,x,y+34,3,butter);
    c.fillRect(x-14,y+35-lift,29,6,gold);
    for(int s=-1;s<=1;s+=2)c.drawEllipse(x+s*4,y+32-lift,4,3,butter);
  }
  if(acts("valentines"))heart(c,x,y+36+bob,6,red);
  if(acts("picnic")) {
    int bx=x+43+flap,by=y-24+int(wave*10);
    for(int s=-1;s<=1;s+=2)c.fillEllipse(bx+4*s,by,4,5+flap,gold);
    c.drawFastVLine(bx,by-5,10,ink);
  }
  if(acts("nye")||acts("birthday")||acts("custom")||acts("anniversary")) {
    int a=x+45+flap,b=y+1+2*bob;
    c.drawLine(x+23,y+35,a,b,cream);
    sparkle(c,a,b,6+flap/2,butter);
    for(int s=-1;s<=1;s+=2) sparkle(c,a+s*8,b+flap*s,2,rose);
  }
  if(weather==WeatherKind::Rain||weather==WeatherKind::Storm) {
    c.drawLine(x-26,y+35,x-48,y-9,butter);
    c.fillEllipse(x-48,y-13,15,8,ink);
    c.fillEllipse(x-48,y-13,14,7,rgb565(64,152,181));
    c.fillTriangle(x-61,y-10,x-35,y-10,x-48,y-23,jade);
    c.drawFastHLine(x-61,y-10,27,butter);
  }
  if(weather==WeatherKind::Snow) {
    for(int s=-1;s<=1;s+=2)c.fillEllipse(x+s*40,y+10+flap,6,2,cream);
  }
  if(reacting) {
    int ry=y-13-(reduced?0:reactionMs/46);
    if(action==PetAction::Feed) {
      c.fillCircle(x+46,ry,8,gold);c.fillCircle(x+43,ry,2,wine);c.fillCircle(x+48,ry+3,2,wine);
    } else if(action==PetAction::Care) {
      for(int j=0;j<3;j++)c.drawCircle(x+40+4*j,ry-j*7,j+3,cream);
    } else if(action==PetAction::Play) {
      c.fillCircle(x+45,ry,8,rose);c.drawCircle(x+45,ry,6,butter);
    } else heart(c,x+45,ry,4,rose);
    sparkle(c,x-40,ry-9,3,butter);
  } else if(closed && !flinch) c.text(x+39,y-31,"z",cream,2);
}
