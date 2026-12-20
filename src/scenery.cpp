// Morrow's little theatre. Original pixel artwork, drawn directly in RGB565.
// All motion is a function of one frame timestamp, including the painted grain.
#include "scenery.h"
#include <string.h>

namespace {
using Ink = uint16_t;
constexpr Ink C(uint32_t hex) {
  return rgb565(hex >> 16, (hex >> 8) & 255, hex & 255);
}
constexpr Ink ink = C(0x15122b), gold = C(0xffbf55), glint = C(0xfff3c1);
constexpr Ink red = C(0xe63c59), rose = C(0xff8790), pine = C(0x143d43);
constexpr Ink mint = C(0x83e0bb), snow = C(0xe5f4ff), bark = C(0x472836);
constexpr Ink plum = C(0x392340), grape = C(0x694567);
enum Set : uint8_t {
  Wild, Dawn, Glass, Clover, Eggs, Picnic, Manor, Eve, Tree, Hearth, City,
  Party, Garden
};

Set setOf(const char* name) {
  static const char* const names[] = {
    "neutral", "newyear", "valentines", "patrick", "easter", "picnic",
    "halloween", "eve", "christmas", "stephens", "nye", "custom", "anniversary"
  };
  if (name && *name) {
    for (unsigned i = 0; i < sizeof(names) / sizeof(*names); ++i)
      if (!strcmp(name, names[i])) return static_cast<Set>(i);
    if (!strcmp(name, "birthday") || !strcmp(name, "cake")) return Party;
    if (!strcmp(name, "garden")) return Garden;
  }
  return Wild;
}

// A sky, far bank, near bank and turf for each theatre set.
struct Paint { Ink zenith, horizon, far, nearBank, grass; };
constexpr Paint colors[] = {
  {C(0x476594),C(0xffcdac),C(0x877799),C(0x396570),C(0x245157)},
  {C(0x6a639f),C(0xffb779),C(0xb37281),C(0x65486d),C(0x493654)},
  {C(0x62325c),C(0xffaa97),C(0x9f4b73),C(0x60344c),C(0x452a47)},
  {C(0x338dba),C(0xc8f4ce),C(0x69ac8e),C(0x439365),C(0x226044)},
  {C(0x46a6cb),C(0xffedb5),C(0x9bbd99),C(0x77ae77),C(0x447f61)},
  {C(0x488ba2),C(0xffdf8f),C(0x72a891),C(0x50876b),C(0x2a6456)},
  {C(0x241439),C(0xd67a55),C(0x694264),C(0x402545),C(0x241a32)},
  {C(0x1d254e),C(0x9d8bbf),C(0x535586),C(0x363768),C(0x67323a)},
  {C(0x12475a),C(0xa6c8bc),C(0x517487),C(0x235263),C(0x224243)},
  {C(0x675779),C(0xffcc98),C(0x9b7290),C(0x68495e),C(0x873c36)},
  {C(0x131638),C(0x9d527f),C(0x503661),C(0x302452),C(0x1a1835)},
  {C(0x8062a4),C(0xffc690),C(0xbb719a),C(0x744f83),C(0x523d69)},
  {C(0x6570a4),C(0xffd498),C(0xb47c8c),C(0x597369),C(0x345258)}
};

int wave(uint32_t t, int span) {
  int n = t % (span * 2);
  return n > span ? 2 * span - n : n;
}
int magnitude(int x) { return x < 0 ? -x : x; }

class World {
  Canvas& c;
  const Set stage;
  const WeatherKind wx;
  const bool dark;
  const uint32_t ms;
  Paint p;
  Ink leaves = C(0x234d4b), tips = C(0x478475);
  bool band(int y, int end) const { return y <= c.bottom() && end >= c.top(); }
  void box(int x,int y,int w,int h,Ink v) { c.fillRect(x,y,w,h,v); }
  void line(int x,int y,int u,int v,Ink color) { c.drawLine(x,y,u,v,color); }
  void dot(int x,int y,int r,Ink v) { c.fillCircle(x,y,r,v); }
  void tri(int x,int y,int a,int b,int d,int e,Ink v) {
    c.fillTriangle(x,y,a,b,d,e,v);
  }
  void oval(int x,int y,int rx,int ry,Ink v) { c.fillEllipse(x,y,rx,ry,v); }
  void sparkle(int x,int y,int r,Ink v) {
    box(x-r,y,r*2+1,1,v);
    box(x,y-r-1,1,r*2+3,v);
  }
  // Soft local light on the paint underneath, with no second framebuffer.
  void halo(int x,int y,int r,Ink v) {
    if (!band(y-r,y+r)) return;
    for (int d=-r;d<=r;d+=2) {
      int wind=r-magnitude(d)/2;
      c.tint(x-wind,y+d,2*wind,2,v,29-magnitude(d)*21/r);
    }
  }
  void wash(int a,int b,Ink hi,Ink lo) {
    int y = c.top() > a ? c.top() : a;
    int end = c.bottom() < b ? c.bottom() : b;
    for (; y <= end; ++y)
      c.drawFastHLine(0,y,320,mixColor(hi,lo,255*(y-a)/(b-a)));
  }
  void cloud(int x,int y,Ink a) {
    if (!band(y-11,y+4)) return;
    box(x-26,y,57,3,a); box(x-34,y+2,74,1,a);
    oval(x-10,y,10,5,a); oval(x,y-2,10,9,a); oval(x+13,y,9,5,a);
    box(x+21,y+5,23,1,a); box(x-48,y,13,1,a);
  }
  void sky() {
    if (!band(0,147)) return;
    wash(0,40,p.zenith,p.zenith);
    wash(40,147,p.zenith,p.horizon);
    if (dark) {
      for (int i=0;i<45;++i) {
        int x=(i*107+i*i*3+13)%320, y=43+(i*29+i*i)%74;
        if ((i+ms/770)%11==0) sparkle(x,y,1,glint);
        else c.drawPixel(x,y,i%3 ? snow : C(0xffc87e));
      }
    }
    // A few cirrus bands keep the sky alive even on clear days.
    for (int i=0;i<11;++i) {
      int y=59+i*37%62, x=(i*127+ms/390)%385-52;
      int w=12+(i*17)%47;
      Ink shade=mixColor(p.zenith,p.horizon,(y-32)*2);
      box(x,y,w,1,shade); box(x+5,y-1,w/2,1,shade);
    }
    const bool dim = wx == WeatherKind::Rain || wx == WeatherKind::Storm;
    if ((!dim && wx != WeatherKind::Cloudy) || stage==Manor || stage==Eve || stage==Dawn) {
      int x = stage==Dawn ? 205 : stage==Eve || stage==Hearth ? 145 :
              stage==City ? 84 : stage==Manor ? 222 : 214;
      int y = stage==Dawn ? 106 : 76;
      int r = stage==Manor || stage==Dawn ? 22 : 14;
      Ink disc = stage==Manor ? C(0xffb76a) : dark ? snow : glint;
      Ink glow = mixColor(p.zenith,p.horizon,85);
      for (int j=3;j>0;--j) dot(x,y,r+3*j,mixColor(glow,disc,105-j*28));
      dot(x,y,r,disc);
      if (dark && stage!=Manor && stage!=Eve && stage!=Dawn)
        dot(x+6,y-5,r-2,glow);
      if (stage==Manor || stage==Eve) {
        Ink crater = mixColor(disc,p.far,47);
        dot(x-6,y+5,3,crater); dot(x-3,y+8,2,crater); dot(x+6,y-8,2,crater);
      }
    }
    if (dim || wx==WeatherKind::Cloudy || stage==Clover || stage==Dawn) {
      for (int j=0;j<5;++j) {
        int x=(j*107+ms/(j%2?124:91))%424-52;
        int y=64+(j*17)%41;
        Ink base=mixColor(p.zenith,p.horizon,(y-40)*2);
        cloud(x,y,mixColor(base,dim ? ink : snow,dim || dark ? 55 : 123));
      }
    }
  }

  void fir(int x,int base,int h,Ink shade) {
    if (!band(base-h,base)) return;
    for (int n=0;n<3;++n) {
      int radius=h*(n+3)/28, tip=base-h+n*h/4;
      int edge=tip+h/2;
      tri(x,tip,x-radius,edge,x+radius,edge,shade);
      if (wx==WeatherKind::Snow)
        line(x,tip,x-radius+1,edge-2,snow);
    }
  }
  void hillside(int y, int seed, Ink color, bool wood) {
    if (!band(y-35,y+23)) return;
    // Slopes share vertices; close each span to the same baseline.
    int last=y;
    for (int x=0;x<320;x+=32) {
      int edge=y+(wave(x+seed,87)-42)/3+(x*seed%7)-3;
      int lower=edge>last?edge:last;
      box(x,lower,32,y+24-lower,color);
      tri(x,last,x+32,edge,x+(edge>last ? 0 : 32),lower,color);
      if (wood) {
        for (int i=0;i<4;++i)
          fir(x+i*8,last+(edge-last)*i/4+4,10+(x*3+i*11)%16,color);
      }
      last=edge;
    }
  }
  void land() {
    if (!band(68,239)) return;
    bool wooded=stage==Wild || stage==Tree || stage==Eve || stage==Picnic ||
                stage==Hearth || stage==Garden;
    wash(144,239,p.grass,mixColor(p.grass,ink,133));
    hillside(120,51,p.far,wooded);
    hillside(138,124,p.nearBank,wooded);
    if (stage==Wild || stage==Dawn || stage==City) {
      // The inlet and its short reflected brushstrokes.
      wash(143,168,mixColor(p.horizon,p.nearBank,115),p.grass);
      for (int i=0;i<38;++i) {
        int y=144+(i*7)%23;
        int x=(i*89+wave(ms/350+i,5))%316;
        box(x,y,3+i%15,1,mixColor(p.nearBank,p.horizon,i%2 ? 152 : 53));
        if (i%2) box(209+(i*17)%22,y,4+i%7,1,mixColor(p.horizon,glint,94));
      }
      tri(0,131,102,150,0,161,p.nearBank);
      tri(320,130,236,152,320,155,p.nearBank);
      tri(0,154,184,172,0,181,p.grass);
      tri(320,150,80,173,320,177,p.grass);
    }
    if (!band(159,239)) return;
    Ink blade=mixColor(p.nearBank,p.grass,86);
    for (int i=0;i<85;++i) {
      int x=(i*131+i*i*7)%320, y=165+(i*11)%57;
      if (!band(y-3,y)) continue;
      box(x,y,2+i%8,1,blade);
      if (i%4==0) line(x,y,x-2,y-3,blade);
    }
  }
  void lantern(int x,int y) {
    halo(x,y,18,gold);
    dot(x,y,10,C(0x935243)); dot(x,y,7,C(0xda7441));
    tri(x,y-10,x-7,y-5,x+7,y-5,ink);
    box(x-5,y-5,11,13,ink);
    box(x-3,y-4,7,10,gold); box(x-1,y-2,3,7,glint);
    box(x-7,y+6,15,2,bark); box(x-2,y+8,5,2,ink);
    if ((ms/430)%3) sparkle(x+1,y,1,glint);
  }
  void bough(int x,int sign,bool bare) {
    if (!band(39,185)) return;
    tri(x-12,178,x+sign*5,25,x+14,178,ink);
    tri(x-18,179,x,144,x+22,179,ink);
    line(x-3,138,x,67,plum); line(x,172,x-4,140,grape);
    for (int i=0;i<4;++i) {
      int y=58+i*21, u=x+sign*(31-i*4);
      tri(x,y+13,x,y+1,u,y-14,ink);
      tri(u,y-14,u-sign*8,y-7,u+sign*24,y-18,ink);
      line(u,y-14,u+sign*3,y-28,ink);
      line(u+sign*16,y-16,u+sign*24,y-24,ink);
      if (bare) continue;
      for (int k=0;k<8;++k) {
        int px=u+sign*((k*17)%47-24), py=y-19+((k*11)%13)-7;
        Ink leaf=k%3?mixColor(leaves,ink,67):leaves;
        dot(px,py,6+(k%4),leaf);
        line(px-3,py+5,px+2,py+4,wx==WeatherKind::Snow?snow:tips);
      }
    }
    if (!bare) {
      box(x+sign*42,75,1,25,bark);
      lantern(x+sign*42,101);
    }
  }
  void cottage() {
    bough(13,1,false);
    fir(313,161,96,pine); fir(242,160,52,pine);
    if (band(57,163)) {
      // A tiny crooked cottage, lit from within, with a witch-cap dormer.
      for (int i=0;i<5;++i) {
        int t=(i*8+ms/171)%40;
        dot(291-t/4+wave(t/3,3),98-t,2+t/12,mixColor(p.far,p.horizon,96));
      }
      box(286,88,9,26,bark); box(284,86,13,4,plum);
      box(252,119,51,39,C(0x8e5559));
      box(251,119,29,39,C(0xc97b61));
      tri(267,85,242,125,311,125,ink); tri(267,85,293,97,311,125,plum);
      tri(267,91,249,124,285,124,C(0xb06a5d));
      line(268,85,243,125,wx==WeatherKind::Snow?snow:gold);
      line(265,91,283,125,bark);
      box(248,125,57,3,bark);
      dot(267,115,6,bark); dot(267,115,4,gold);
      box(266,111,2,9,bark); box(262,114,10,2,bark);
      for (int i=0;i<2;++i) {
        int x=i?287:255;
        box(x-2,131,13,15,bark);
        box(x,133,9,11,gold); box(x+1,134,3,4,glint);
        box(x+4,133,1,11,bark); box(x,138,9,1,bark);
        box(x-3,146,15,2,plum);
      }
      box(269,137,12,22,ink); dot(275,137,6,ink);
      box(271,138,8,19,bark); dot(277,147,1,gold);
      box(250,156,56,4,bark);
    }
    for (int i=0;i<6;++i)
      oval(276-i*i*3,161+i*7,8+i*2,2+i/3,mixColor(p.grass,p.horizon,74));
    for (int i=0;i<15;++i) {
      int x=13+(i*87)%292+wave(ms/460+i,5);
      int y=125+(i*47)%64-wave(ms/270+i*4,7);
      if ((i+ms/404)%5<2) sparkle(x,y,1,glint);
      else c.drawPixel(x,y,mint);
    }
  }

  void flower(int x,int y,int r,Ink s) {
    dot(x,y-r,r,s); dot(x-r,y,r,s); dot(x+r,y,r,s); dot(x,y+r,r,s);
    dot(x,y,r-1>0?r-1:1,gold);
  }
  void vine(int x,int y,int n) {
    for (int i=0;i<n;++i) {
      int u=x+wave(i*3,8)-4, v=y+9*i;
      if (!band(v-10,v+6)) continue;
      line(u,v,u+wave((i+1)*3,8)-wave(i*3,8),v+10,pine);
      tri(u,v,u-10,v-7,u-4,v+2,C(0x2a615c));
      tri(u,v,u+9,v-6,u+6,v+1,C(0x56936d));
      if (i%2) {
        dot(u,v,6,C(0x8e2048)); dot(u-1,v-2,5,red);
        c.drawCircle(u,v-1,3,rose); dot(u-1,v,2,C(0x9c1e49));
        box(u-4,v-5,4,1,glint);
      }
    }
  }
  void flame(int x,int y,int i) {
    int sway=wave(ms/180+i*5,4)-2;
    halo(x,y,13,gold);
    dot(x,y,4,C(0xff8238)); tri(x-3,y,x+sway,y-9,x+3,y,gold);
    oval(x,y+1,2,3,glint);
  }
  void glasshouse(bool garden) {
    Ink frame=garden ? bark : C(0x291832);
    // Lancet windows, leaded diamonds and a rose-window finial.
    for (int a=0;a<5;++a) {
      int x=a*72+16;
      box(x-3,46,7,125,frame); box(x+1,46,1,126,C(0xab7365));
      box(x-6,99,13,5,frame);
      for (int i=0;i<2;++i) {
        int s=i==0?1:-1;
        tri(x,108,x,86,x+s*11,76,frame);
        for (int j=0;j<3;++j) line(x+s*2,101+j,x+s*36,55+j,frame);
        if (!garden) {
          line(x,125,x+s*36,87,frame);
          line(x,88,x+s*36,126,frame);
        }
      }
      if (a<4) {
        c.drawCircle(x+36,80,10,frame);
        c.drawCircle(x+36,80,8,gold);
        sparkle(x+36,80,5,frame);
      }
    }
    for (int i=0;i<3;++i) box(0,125+i*12,320,2,frame);
    if (!garden) {
      for (int i=0;i<9;++i) line(0,37+i,319,37+i,frame);
      box(0,162,320,38,C(0x372039));
      for (int i=0;i<7;++i) {
        box(0,162+i*7,320,1,grape);
        for (int x=-20;x<320;x+=41) box(x+i%2*20,162+i*7,1,7,grape);
      }
    }
    vine(15,48,13); vine(87,58,11); vine(303,47,14); vine(233,50,5);
    for (int a=0;a<2;++a) {
      int x=a?272:48;
      if (garden) {
        // Bench in the memory garden, engraved paired heart.
        for (int i=0;i<4;++i) box(x-31,128+i*7,62,5,bark);
        box(x-33,153,66,5,C(0xc1805e));
        box(x-28,156,5,18,bark); box(x+23,156,5,18,bark);
        dot(x-4,137,5,rose); dot(x+4,137,5,rose);
        tri(x-9,137,x+9,137,x,147,rose);
        for (int i=0;i<5;++i) flower(x-24+i*12,176+wave(i*4,5),3,i%2?rose:glint);
      } else {
        for (int j=-1;j<=1;++j) {
          int u=x+j*15, y=113+19*magnitude(j)+j*4;
          oval(u,170,11,3,ink);
          box(u-6,y,13,170-y,C(0xd48568));
          box(u-4,y,8,168-y,C(0xffdb9c));
          box(u-5,y,3,9+wave(j+3,4),glint);
          oval(u,y,6,2,glint); box(u,y-7,1,7,bark);
          flame(u,y-7,u);
        }
        vine(x-31,165,3); vine(x+27,158,4);
      }
    }
    for (int i=0;i<19;++i) {
      int x=(i*127+wave(ms/99+i,18))%320, y=(i*83+ms/94)%157+40;
      line(x,y,x+2,y+2,i%2?red:rose); box(x+1,y,3,2,i%3?rose:glint);
    }
  }
  void clovers() {
    // Layered patchwork fields, dry-stone walls and a round tower.
    for (int i=0;i<3;++i) {
      int x=60+i*113;
      oval(x,144+i*4,90,29-i*3,i%2?p.far:p.nearBank);
      for (int j=0;j<9;++j) {
        int u=x-51+j*13, y=129+wave(j*4,13)+i*4;
        box(u,y,12,2,p.grass); box(u+1,y-1,3,2,p.grass);
      }
    }
    box(266,90,21,49,C(0x75624e)); box(266,90,12,49,C(0xaa966f));
    tri(262,92,276,66,291,92,pine); line(263,92,276,67,glint);
    for (int j=0;j<6;++j) {
      box(266,94+j*7,20,1,C(0x856f50)); box(269+(j%3)*6,94+j*7,1,5,bark);
    }
    box(273,96,6,11,ink); box(273,123,6,15,ink);
    box(249,125,6,17,p.grass); box(245,128,14,4,p.grass); dot(252,130,5,p.grass);
    oval(284,162,73,28,p.grass);
    for (int j=0;j<22;++j) {
      int x=(j*71)%323, y=142+(j*41)%54, r=2+j%3;
      Ink leaf=j%2?C(0x65d877):C(0x97e264);
      x+=wave(ms/250+j*3,4); line(x,y,x-3,y+r*3,C(0x50983d));
      dot(x-r,y,r,leaf); dot(x+r,y,r,leaf); dot(x,y-r,r,leaf);
      c.drawPixel(x,y,glint);
    }
    for (int j=0;j<7;++j) {
      int x=(j*103+ms/174)%360-20, y=77+(j*43)%50+wave(ms/214+j,5);
      dot(x-2,y,2,mint); dot(x+2,y,2,mint); dot(x,y-2,2,mint);
      line(x,y,x+2,y+3,mint);
    }
  }

  void egg(int x,int y,Ink paint,Ink stripe,int phase) {
    int lift=wave(ms/97+phase,36)-21;
    if (lift<0) lift=0;
    oval(x,y+14,16,4,pine);
    if (lift) {
      dot(x,y-lift/2,10,gold); dot(x-4,y-2-lift/2,1,ink);
      dot(x+4,y-2-lift/2,1,ink);
      tri(x-3,y+1-lift/2,x+3,y+1-lift/2,x,y+4-lift/2,C(0xde632d));
    }
    // Draw the shell in two profiled halves; the chick stays behind the seam.
    for (int i=0;i<=12;++i) {
      int u=12-(i*i)/15;
      box(x-u,y-i-lift,2*u+1,1,i==6||i==7?stripe:paint);
      box(x-u,y+i,2*u+1,1,i==6||i==7?stripe:paint);
    }
    for (int i=-12;i<12;i+=6) {
      tri(x+i,y-lift,x+i+6,y-lift,x+i+3,y+3-lift,stripe);
      tri(x+i,y,x+i+6,y,x+i+3,y-3,paint);
      dot(x+i+3,y+4,1,stripe);
    }
    box(x-6,y-9-lift,3,2,glint);
  }
  void spring(bool picnic) {
    if (picnic) {
      bough(9,1,false); bough(311,-1,false);
      // A trapezoid of gingham with a plaited hamper.
      for (int i=0;i<5;++i) {
        int start=231-i*3;
        for (int j=0;j<13;++j)
          box(start+j*8,150+i*7,8,7,(i+j)%2?rose:i%2?glint:red);
      }
      c.drawCircle(268,144,17,bark); c.drawCircle(268,144,16,gold);
      box(248,145,41,20,C(0x9f4d38)); box(246,143,45,5,bark);
      for (int i=0;i<4;++i)
        for (int j=0;j<6;++j)
          box(249+j*6+i%2*2,149+i*4,5,2,C(0xf4af5d));
      dot(258,140,6,red); dot(268,138,7,gold); dot(276,140,6,red);
      box(246,144,44,2,gold);
    } else {
      for (int i=0;i<2;++i) box(0,122+i*17,320,5,C(0xd6ac91));
      for (int x=0;x<320;x+=15) {
        box(x,117,10,39,glint); box(x+8,117,2,39,C(0xe4b992));
        tri(x,117,x+5,110,x+9,117,glint);
      }
      for (int i=0;i<8;++i) {
        int x=i<4?i*29+6:225+(i-4)*29;
        dot(x,151,23,p.grass);
        flower(x-6,139,3,i%2?rose:snow);
        flower(x+8,145,3,i%2?gold:rose);
      }
      egg(47,154,C(0xce8fea),glint,13); egg(79,165,gold,red,44);
      egg(285,147,rose,glint,55); egg(253,161,C(0x83ceff),plum,19);
      egg(302,170,C(0xc28bff),glint,8);
    }
    for (int i=0;i<21;++i) {
      int x=(i*121+10)%319, y=179+(i*29)%19, drift=wave(ms/308+i*5,4)-2;
      if (picnic && x>224 && x<300) continue;
      line(x,y,x+drift,y-10,pine); line(x,y-3,x+4,y-6,mint);
      flower(x+drift,y-10,2+i%2,i%3==0?rose:i%3==1?glint:C(0xda98ff));
    }
    for (int i=0;i<5;++i) {
      int x=21+((i*93+wave(ms/91+i*23,35))%282);
      int y=74+(i*37)%57+wave(ms/133+i*7,10);
      int r=wave(ms/108+i,3)+1;
      oval(x-r,y,r,4,i%2?rose:gold); oval(x+r,y,r,4,i%2?rose:gold);
      dot(x-r,y+4,2,grape); dot(x+r,y+4,2,grape);
      box(x,y-3,1,9,ink);
    }
  }

  void manor() {
    bough(9,1,true);
    // The crumbling off-centre house has two spires and a dark front gable.
    if (band(44,162)) {
      Ink timber=C(0x291733), slate=C(0x14132b);
      tri(224,150,276,111,330,151,timber);
      box(246,102,71,49,timber);
      tri(238,107,265,80,314,107,slate);
      tri(260,104,300,75,324,103,slate);
      for (int i=0;i<2;++i) {
        int x=i?299:256, y=i?71:86, r=i?14:10;
        box(x-r,y,2*r,149-y,timber); box(x+3,y,r-3,148-y,slate);
        tri(x-r-5,y+3,x+4,y-24,x+r+5,y+3,slate);
        line(x-r-4,y+1,x+4,y-24,grape);
        line(x+4,y-32,x+4,y-19,ink); box(x,y-29,9,1,ink);
        for (int j=0;j<3;++j) box(x-r,y+6+j*15,2*r,1,C(0x573043));
      }
      box(265,104,25,48,bark);
      tri(260,108,276,79,296,108,slate);
      line(260,108,276,79,C(0xb16a65));
      dot(277,101,5,gold); box(276,95,2,12,timber); box(271,100,12,2,timber);
      dot(277,135,8,ink); box(269,135,17,17,ink);
      box(276,127,2,24,grape); dot(281,139,1,gold);
      for (int i=0;i<7;++i) {
        int x=i==6?274:i%2?297:253, y=i==6?112:(i%2?80:93)+i/2*16;
        Ink light=(i+ms/874)%9==0?C(0x8e383e):C(0xf38948);
        box(x-1,y,9,11,slate); dot(x+3,y,4,slate);
        box(x,y,7,9,light); dot(x+3,y,3,light);
        if (i%2 || i==6) {
          int u=x+wave(ms/432+i*7,11)-2;
          if (u>=x && u<=x+6) {
            dot(u,y+2,2,ink); tri(u,y+3,u-3,y+8,u+3,y+8,ink);
          }
        }
        box(x+3,y-3,1,12,timber); box(x,y+3,7,1,timber);
      }
    }
    for (int k=0;k<6;++k) {
      int x=13+k*18,y=137+(k*11)%23;
      dot(x,y,6,plum); box(x-6,y,13,16,plum);
      box(x,y,1,9,grape); box(x-3,y+3,7,1,grape);
    }
    // Iron gates recede towards an empty centre.
    for (int i=0;i<2;++i) {
      int sign=i?-1:1, x=i?319:0;
      line(x,125,x+sign*87,151,ink); line(x,129,x+sign*87,155,ink);
      box(i?232:0,169,88,3,ink);
      for (int j=0;j<11;++j) {
        int u=x+sign*j*8,y=121+j*2;
        box(u-1,y,3,179-y,ink); tri(u-3,y,u,y-7,u+3,y,ink);
        c.drawCircle(u+4,161,4,ink);
      }
      int u=x+sign*84;
      box(u-5,133,11,47,ink); box(u-8,132,17,4,plum);
      dot(u,127,6,ink); dot(u-1,125,2,grape);
    }
    for (int i=0;i<4;++i) {
      int x=65+i*47+(ms/152)%42, y=63+wave(ms/195+i*5,9)+7*(i%2);
      int wing=wave(ms/98+i,5);
      tri(x,y,x-9,y-wing,x-4,y+3,ink);
      tri(x,y,x+9,y-wing,x+4,y+3,ink); dot(x,y+1,2,ink);
    }
    mist(155,grape);
    for (int i=0;i<5;++i) {
      int open=wave(ms/(139+i*37)+i*17,24);
      if (open<8) continue;
      int x=i<3?20+i*32:258+42*(i-3),y=163+(i*19)%23;
      oval(x+5,y,14,6,ink);
      for (int s=-1;s<=1;s+=2) {
        int u=x+5+s*5;
        box(u-2,y,5,open<10?1:2,red); box(u,y,1,2,glint);
        line(u,y,u+s*3,y-2,red);
      }
    }
  }

  void rope(int y, int spacing, bool flags) {
    for (int x=-6;x<326;x+=6) {
      int arc=wave(x+spacing*2,spacing);
      int v=y+13-(spacing-arc)*(spacing-arc)*13/(spacing*spacing);
      int phase=(x+6)/6;
      box(x,v,7,2,bark);
      if (flags && phase%3==0) {
        tri(x-7,v,x+6,v,x,v+12,phase%4==0?mint:phase%4==1?rose:phase%4==2?gold:red);
      } else if (!flags && phase%2==0) {
        Ink l=phase%6==0?red:phase%6==2?gold:mint;
        box(x,v,1,5,ink); dot(x,v+6,3,l); dot(x,v+6,1,glint);
        if ((phase+ms/445)%9==0) sparkle(x,v+6,4,glint);
      }
    }
  }
  void parcel(int x,int y,int w,int h,Ink color,Ink ribbon,bool opening) {
    if (!band(y-h-18,y+4)) return;
    int lift=opening ? wave(ms/90,34)-21 : 0;
    if (lift<0) lift=0;
    oval(x,y+1,w/2+4,3,ink); box(x-w/2,y-h,w,h,color);
    box(x+w/4,y-h,w/4,h,mixColor(color,ink,96));
    box(x-2,y-h,4,h,ribbon); box(x-w/2,y-h/2,w,2,ribbon);
    int lid=y-h-lift;
    if (lift>2) {
      box(x-w/2+2,y-h-1,w-4,2,glint);
      sparkle(x+3,lid+lift/2,2,glint); sparkle(x-6,lid+lift/2,1,gold);
    }
    box(x-w/2-2,lid-2,w+4,5,color); box(x-w/2-1,lid-2,w+2,1,rose);
    box(x-2,lid-2,4,5,ribbon);
    for (int j=-1;j<=1;j+=2) {
      c.drawEllipse(x+j*4,lid-5,4,3,ribbon);
      line(x,lid-2,x+j*7,lid-5,ribbon);
    }
  }
  void christmasTree(int x,int y) {
    if (!band(y-14,y+128)) return;
    oval(x,y+116,47,6,C(0x142232));
    box(x-7,y+91,15,24,bark); box(x-6,y+96,3,17,C(0xc27446));
    const Ink boughs[]={C(0x155345),C(0x197651),C(0x339567),C(0x65b779)};
    for (int row=4;row>=0;--row) {
      int r=14+row*7, tip=y+row*16, bottom=tip+35;
      tri(x,tip,x-r,bottom,x+r,bottom,pine);
      for (int j=-3;j<=3;++j) {
        int u=x+j*r/3, edge=bottom-magnitude(j)*2;
        tri(x,tip,u-6,edge,u+6,edge-4,boughs[(3+j+row)%3]);
        tri(x,tip+8,u-5,edge-4,u,edge+3,boughs[(4+j+row)%3]);
        line(u,edge+1,u+4,edge-4,boughs[3]);
        if (wx==WeatherKind::Snow) box(u-3,edge,7,2,snow);
      }
    }
    // Strings of pearls drape in catenary arcs, behind the glass ornaments.
    constexpr Ink baubles[]={red,C(0xffbf55),C(0xaf89ff),C(0x3cd8e0)};
    for (int row=0;row<5;++row) {
      int r=10+row*7;
      for (int j=-r;j<=r;++j) {
        int v=y+20+row*17-j*j*8/(r*r);
        box(x+j,v,1,2,gold);
        if (j%4==0) box(x+j,v,1,1,glint);
      }
      for (int j=0;j<=row+1;++j) {
        int i=j+row*3, u=x-r+2+j*(2*r-4)/(row+1);
        int v=y+26+row*17-(u-x)*(u-x)*6/(r*r);
        box(u,v-5,1,5,gold); dot(u,v,4,pine); dot(u,v,3,baubles[i%4]);
        box(u-1,v-2,2,2,glint);
        if ((ms/407+i*3)%11<2) sparkle(u,v,5,glint);
      }
    }
    halo(x,y-2,19,gold);
    dot(x,y-2,10,C(0xd7893a)); dot(x,y-2,8,gold);
    tri(x,y-14,x-3,y,x+3,y,glint); tri(x-11,y-6,x+11,y-6,x,y+2,glint);
    tri(x-7,y+6,x,y-6,x+7,y+6,glint); sparkle(x,y-3,3,gold);
    parcel(x-22,y+121,24,16,red,gold,true);
    parcel(x+22,y+119,26,22,gold,red,false);
    parcel(x+2,y+128,20,13,C(0x34758a),glint,false);
  }

  void sleigh() {
    // Skyline silhouette visible intermittently through the window.
    int x=237-static_cast<int>((ms/54)%370);
    if (x<18 || x>217) return;
    int y=77+wave(ms/288,4);
    box(x,y,17,6,ink); line(x-4,y-4,x,y+4,ink);
    box(x-2,y+8,24,1,ink); line(x-6,y+5,x-2,y+8,ink);
    dot(x+5,y-3,3,ink); tri(x+4,y-4,x+8,y-10,x+12,y-5,ink);
    box(x+9,y-4,6,5,ink); line(x,y+3,x-22,y-1,ink);
    oval(x-19,y-2,6,3,ink); box(x-25,y-7,3,6,ink);
    line(x-25,y-6,x-27,y-10,ink); line(x-23,y-6,x-21,y-10,ink);
    int step=wave(ms/130,4);
    line(x-22,y,x-25+step,y+5,ink); line(x-16,y,x-13-step,y+5,ink);
    dot(x-27,y-5,1,red);
  }
  void hearth(bool eve) {
    // Wainscot and timber floor with brass inlay; the tall left window opens
    // onto the same weather as the exterior scenes.
    if (eve) sleigh();
    for (int i=0;i<3;++i) {
      int x=i==0?0:i==1?96:211;
      box(x,39,9,123,bark); box(x+1,39,2,123,C(0xa36751));
    }
    box(0,103,215,5,bark); box(0,108,215,1,gold);
    box(0,150,320,13,bark); box(0,148,320,3,C(0xba7049));
    wash(160,239,C(0xa95939),bark);
    for (int i=0;i<6;++i) {
      int y=163+i*12;
      box(0,y,320,2,bark);
      for (int j=0;j<5;++j) box(j*78+i%2*37,y,1,12,bark);
    }
    if (band(40,183)) {
      // Mortared chimney with uneven bricks.
      box(221,39,99,124,bark);
      for (int row=0;row<14;++row) {
        int y=row*9+40;
        for (int j=0;j<5;++j) {
          int x=222+j*25+row%2*11;
          box(x,y,23,8,(row+j)%3==0?C(0x864342):C(0x713439));
          box(x+2,y+1,18,1,C(0xa84f42));
        }
      }
      box(231,100,79,60,C(0xb86142)); box(235,104,71,56,ink);
      box(241,114,59,46,C(0x572235));
      box(215,92,105,9,bark); box(214,90,106,4,C(0xf5a559));
      box(220,158,100,10,bark); box(220,158,100,3,C(0xf5a559));
      for (int j=0;j<5;++j) {
        int x=250+j*10, y=149-(j%2)*2,h=15+wave(ms/74+j*9,13);
        tri(x-10,y,x-2+wave(ms/81+j,5),y-h,x+11,y,C(0xf45325));
        dot(x,y,8,C(0xf45325)); tri(x-6,y+4,x+2,y-h+7,x+7,y+4,gold);
        dot(x,y,4,glint);
        int t=(ms/79+j*17)%35;
        box(x+wave(ms/127+j,5),145-t,1,2,gold);
      }
      line(242,156,297,152,bark); box(245,154,49,4,bark);
      for (int j=0;j<2;++j) {
        int x=228+j*76;
        box(x,101,11,18,red); box(x-5,115,16,8,red);
        dot(x-4,119,4,glint); box(x-2,100,15,5,glint); box(x+6,117,5,5,glint);
      }
      dot(272,66,21,pine); dot(272,66,12,C(0x783c39));
      for (int j=-4;j<=4;++j) {
        int z=16-j*j/2;
        for (int s=-1;s<=1;s+=2) {
          dot(272+j*4,66+s*z,4,C(0x36855b));
          dot(271+j*4,66+s*z,2,j%2?red:gold);
        }
      }
      tri(261,78,272,83,261,88,red); tri(283,78,272,83,283,88,red);
      dot(272,83,3,gold);
    }
    if (eve) {
      parcel(45,180,31,24,red,gold,false); parcel(76,186,26,18,pine,glint,false);
    } else {
      for (int j=0;j<9;++j) {
        int x=(j*91+4)%306, y=172+(j*17)%24;
        tri(x,y,x+12,y-7,x+17,y+1,j%2?red:gold);
        line(x,y,x+19,y+2,glint);
      }
      int x=253;
      oval(x,188,23,4,glint); c.drawCircle(x+13,178,7,glint);
      box(x-12,170,25,17,C(0x4ab4aa)); oval(x,170,12,3,glint);
      oval(x,170,10,2,bark); sparkle(x-3,179,3,glint);
      for (int i=0;i<3;++i) {
        for (int j=0;j<20;++j) {
          int drift=wave(ms/136+j/2+i*4,5);
          box(x-8+i*6+drift,165-j,2,1,mixColor(glint,bark,j*7));
        }
      }
    }
  }

  void fireworks(int x,int y,int shift,Ink color) {
    if (!band(y-37,y+37)) return;
    static constexpr int8_t ray[][2]={{0,-16},{6,-15},{11,-11},{15,-6},
      {16,0},{15,6},{11,11},{6,15},{0,16},{-6,15},{-11,11},{-15,6},
      {-16,0},{-15,-6},{-11,-11},{-6,-15}};
    int t=(ms/79+shift)%64;
    if (t>50) return;
    if (t<10) {
      sparkle(x,y+40-t*4,1,glint); box(x,y+44-t*4,1,6,color); return;
    }
    t-=10;
    for (int j=0;j<16;++j) {
      int radius=t*(78-t)/53-j%2*4;
      int dx=ray[j][0]*radius/16,dy=ray[j][1]*radius/16;
      int u=x+dx, v=y+dy+(t*t/110);
      Ink light=mixColor(glint,color,t*6);
      if (t<29) line(u,v,x+dx*4/5,y+dy*4/5+t*t/110,color);
      if (t<32 || (j+t)%3==0) box(u,v,2,2,light);
      if ((j+t)%7==0) sparkle(u,v,1,glint);
    }
  }
  void town(bool midnight) {
    if (!band(37,161)) return;
    if (midnight) {
      fireworks(48,85,0,rose); fireworks(226,73,11,gold);
      fireworks(117,74,26,mint); fireworks(302,66,8,C(0xee93ff));
    }
    for (int row=0;row<2;++row) {
      for (int j=0;j<18;++j) {
        int x=j*20-row*6, y=99+(j*13+row*7)%21+row*15;
        Ink wall=row?ink:p.nearBank;
        box(x,y,19,146-y,wall);
        if (!midnight) {
          tri(x-3,y,x+10,y-13,x+22,y,wall);
          box(x+14,y-12,3,14,wall);
        } else {
          box(x+7,y-6,8,7,wall); box(x+9,y-12,1,8,wall);
        }
        for (int k=0;k<3;++k)
          for (int z=0;z<3;++z) {
            if ((k*37+j*3+z+row)%4>1 || y+6+k*7>144) continue;
            box(x+4+z*5,y+3+k*7,2,4,(k+j)%4?gold:rose);
          }
      }
    }
    int x=273;
    box(x-17,88,35,64,plum); box(x-13,88,26,63,grape);
    tri(x-20,91,x,48,x+20,91,ink); box(x,44,1,16,gold);
    line(x-19,90,x,48,gold);
    box(x-20,88,41,4,bark); box(x-20,88,41,1,gold);
    for (int i=0;i<5;++i) box(x-13+i*6,124,3,24,ink);
    dot(x,102,17,ink); dot(x,102,15,gold); dot(x,102,13,glint);
    for (int i=-1;i<=1;i++) {
      int a=i==0?11:9;
      box(x+i*5,102-a,1,2,bark); box(x+i*5,101+a,1,2,bark);
      box(x-a,102+i*5,2,1,bark); box(x+a-1,102+i*5,2,1,bark);
    }
    line(x,102,x-1,92,ink); line(x,102,x+(midnight?-3:6),midnight?95:108,ink);
    dot(x,102,1,red);
  }
  void confetti() {
    for (int i=0;i<28;++i) {
      int x=(i*127+wave(ms/118+i*3,14))%320;
      int y=(i*41+ms/(59+5*(i%4)))%149+41;
      Ink shade=(i+ms/362)%3==0?glint:gold;
      box(x,y,(i+ms/201)%2?1:3,3,shade);
      if (i%7==0) sparkle(x,y,2,glint);
    }
  }
  void cake() {
    rope(47,54,true); confetti();
    for (int i=0;i<5;++i) {
      int x=28+i*14+wave(ms/405+i,6), y=86+(i*19)%39+wave(ms/301+i,7);
      line(x,y,x-9,173,glint); oval(x,y,12,16,i%2?rose:C(0x9588ea));
      oval(x-5,y-7,2,4,glint);
    }
    oval(272,178,42,6,bark); oval(272,174,42,5,snow);
    for (int i=0;i<2;++i) {
      int r=33-i*9, y=147-i*23;
      box(272-r,y,r*2,24,red); box(272-r,y+8,r*2,6,rose);
      box(272-r,y+14,r*2,3,glint);
      oval(272,y,r,5,glint);
      for (int j=0;j<6;++j) dot(272-r+4+j*(r*2-8)/5,y+3,4,glint);
    }
    for (int i=0;i<3;++i) {
      int x=255+i*17,y=106-(i%2)*6;
      box(x-2,y,5,124-y,mint); box(x-2,y+5,5,2,glint); flame(x,y-5,x);
    }
  }
  void mist(int y,Ink tint) {
    if (!band(y-10,y+23)) return;
    for (int j=0;j<9;++j) {
      int x=(j*91+ms/131)%475-150;
      int v=y+((j*11)%25)-9;
      for (int k=0;k<4;++k)
        c.tint(x+4*k,v+k*2,80+(j*39)%71-10*k,2,tint,29+(j+k)%3*17);
    }
  }
  void weather() {
    if (wx==WeatherKind::Rain || wx==WeatherKind::Storm) {
      if (wx==WeatherKind::Storm && ms%8300<145) {
        tri(209,46,213,46,199,71,glint); tri(199,71,210,67,195,91,glint);
      }
      if (band(171,201)) {
        for (int i=0;i<4;++i) {
          int x=28+i*88, y=190-(i*41)%15, r=wave(ms/108+i*7,12)+2;
          oval(x,y,20-i,4,C(0x446482)); c.drawEllipse(x,y,r,1+r/6,C(0x9ac4cd));
          box(x-r,y-1,4,1,snow);
        }
      }
      for (int i=0;i<57;++i) {
        int x=(i*83+ms/35)%327,y=(i*113+ms/12)%157+39;
        line(x,y,x-2,y+4+i%4,i%3?C(0x93bdce):snow);
      }
    } else if (wx==WeatherKind::Snow || (stage==Tree && wx==WeatherKind::Unknown)) {
      if (wx==WeatherKind::Snow && band(186,239)) {
        for (int i=0;i<17;++i)
          oval(i*21,198+(i*13)%6,16,6+i%5,i%3?snow:C(0xaccadb));
      }
      for (int i=0;i<63;++i) {
        int x=(i*107+wave(ms/170+i*7,18))%320;
        int y=(i*71+ms/(42+(i%3)*16))%161+39;
        if (i%4==0) dot(x,y,1,snow);
        else c.drawPixel(x,y,glint);
      }
    } else if (wx==WeatherKind::Fog) {
      mist(107,C(0xe4d8d1)); mist(131,C(0xc1cfde)); mist(160,C(0xa6c2c8));
    }
  }

 public:
  World(Canvas& dest, Set palette, Set props, WeatherKind weather, bool night, uint32_t t,
        uint8_t month)
      : c(dest), stage(props), wx(weather),
        dark(night || props==Manor || props==Eve || props==City), ms(t), p(colors[palette]) {
    if (palette==Wild && month>0 && month<=12) {
      if (month==12 || month<3) {
        p={C(0x46618d),C(0xf6c7ae),C(0x8787aa),C(0x406078),C(0x2a4358)};
        leaves=C(0x23505b); tips=C(0x7bbbbe);
      } else if (month<6) {
        p={C(0x478eb1),C(0xffe6c6),C(0x8999a8),C(0x54897a),C(0x366954)};
        leaves=C(0x478060); tips=C(0xffbabe);
      } else if (month<9) {
        p={C(0x3376a0),C(0xffd18c),C(0x7b8d95),C(0x438578),C(0x286053)};
        leaves=C(0x2c7556); tips=C(0x9bd06f);
      } else {
        p={C(0x675587),C(0xffb373),C(0xaa6562),C(0x82464d),C(0x453344)};
        leaves=C(0xa84642); tips=C(0xffbc53);
      }
    }
    if (night) {
      p.zenith=mixColor(p.zenith,C(0x0d112e),165);
      p.horizon=mixColor(p.horizon,C(0x453769),stage==Dawn?85:154);
      p.far=mixColor(p.far,C(0x20244d),153);
      p.nearBank=mixColor(p.nearBank,C(0x171936),134);
      p.grass=mixColor(p.grass,ink,133);
    }
    if (wx==WeatherKind::Cloudy || wx==WeatherKind::Rain || wx==WeatherKind::Fog) {
      int k=wx==WeatherKind::Fog?104:wx==WeatherKind::Rain?131:73;
      Ink overcast=wx==WeatherKind::Fog?C(0xaab3bf):night?C(0x283154):C(0x485d72);
      p.zenith=mixColor(p.zenith,overcast,k);
      p.horizon=mixColor(p.horizon,overcast,k);
    } else if (wx==WeatherKind::Storm) {
      p.zenith=mixColor(p.zenith,C(0x171830),211);
      p.horizon=mixColor(p.horizon,C(0x394263),202);
    } else if (wx==WeatherKind::Snow) {
      p.grass=mixColor(p.grass,snow,night?86:135);
      p.nearBank=mixColor(p.nearBank,snow,night?74:109);
    }
  }
  void render() {
    sky(); land();
    switch (stage) {
      case Wild: cottage(); break;
      case Dawn: town(false); confetti(); break;
      case Glass: glasshouse(false); break;
      case Clover: clovers(); break;
      case Eggs: spring(false); break;
      case Picnic: spring(true); break;
      case Manor: manor(); break;
      // Draw precipitation outside the glass, never across the fire.
      case Eve: weather(); hearth(true); return;
      case Tree:
        rope(41,63,false);
        bough(9,1,false);
        fir(43,168,53,pine); fir(78,168,87,pine);
        parcel(48,180,30,27,red,gold,false);
        parcel(79,187,27,20,gold,red,true);
        christmasTree(270,60);
        break;
      case Hearth: weather(); hearth(false); return;
      case City: town(true); break;
      case Party: cake(); break;
      case Garden: glasshouse(true); break;
    }
    weather();
  }
};
}  // namespace

void drawScenery(Canvas& c, const char* palette, const char* props,
                 WeatherKind weather, bool night, uint32_t ms, uint8_t month) {
  World(c,setOf(palette),setOf(props),weather,night,ms,month).render();
}
