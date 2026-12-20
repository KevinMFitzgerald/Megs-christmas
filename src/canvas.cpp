#include "canvas.h"
#include <math.h>
#include <string.h>
#include <glcdfont.c>  // classic 5x7 glyphs from the pinned Adafruit GFX library

namespace {
inline int low(int a, int b) { return a < b ? a : b; }
inline int high(int a,int b) { return a > b ? a : b; }
inline int edge(int r,int d) { return int(sqrtf(float(r*r-d*d))+.5f); }
void exchange(int& a,int& b) { int t=a; a=b; b=t; }
}
uint16_t mixColor(uint16_t a,uint16_t b,uint8_t amount) {
  int k=(amount+4)>>3;
  uint32_t u=(a | (uint32_t(a)<<16)) & 0x07e0f81f;
  uint32_t v=(b | (uint32_t(b)<<16)) & 0x07e0f81f;
  u=(u+(((v-u)*k)>>5)) & 0x07e0f81f;
  return uint16_t(u | (u>>16));
}
void Canvas::drawFastHLine(int x,int y,int w,uint16_t ink) {
  if (unsigned(y-y0_)>=rows) return;
  int end=low(320,x+w);
  x=high(0,x);
  if (x>=end) return;
  uint16_t* p=pixels_+(y-y0_)*320+x;
  for (;x<end;++x) *p++=ink;
}
void Canvas::drawFastVLine(int x,int y,int h,uint16_t ink) {
  if (unsigned(x)>=320) return;
  int end=low(bottom()+1,y+h);
  for (int j=high(top(),y);j<end;j++) pixels_[320*(j-y0_)+x]=ink;
}
void Canvas::fillRect(int x,int y,int w,int h,uint16_t ink) {
  int end=low(bottom()+1,y+h);
  for (int j=high(top(),y);j<end;j++) drawFastHLine(x,j,w,ink);
}
void Canvas::tint(int x,int y,int w,int h,uint16_t ink,uint8_t amount) {
  for (int j=high(top(),y);j<=bottom() && j<y+h;j++) {
    auto p=pixels_+320*(j-y0_);
    for (int i=high(0,x);i<low(x+w,320);i++) p[i]=mixColor(p[i],ink,amount);
  }
}
void Canvas::drawRect(int x,int y,int w,int h,uint16_t ink) {
  drawFastHLine(x,y,w,ink); drawFastHLine(x,y+h-1,w,ink);
  drawFastVLine(x,y,h,ink); drawFastVLine(x+w-1,y,h,ink);
}
void Canvas::drawLine(int x,int y,int x1,int y1,uint16_t ink) {
  if (!intersects(low(y,y1),high(y,y1))) return;
  int dx=abs(x1-x), dy=-abs(y1-y), sx=x1>x?1:-1, sy=y1>y?1:-1;
  int err=dx+dy;
  for (;;) {
    drawPixel(x,y,ink);
    if (x==x1 && y==y1) return;
    int e=err*2;
    if(e>=dy){err+=dy;x+=sx;}
    if(e<=dx){err+=dx;y+=sy;}
  }
}
void Canvas::fillRoundRect(int x,int y,int w,int h,int r,uint16_t ink) {
  r=low(r,low(w,h)/2);
  for(int j=high(y,top());j<=low(y+h-1,bottom());++j) {
    int d=r-low(j-y,y+h-1-j), a=d>0?r-edge(r,d):0;
    drawFastHLine(x+a,j,w-a*2,ink);
  }
}
void Canvas::drawRoundRect(int x,int y,int w,int h,int r,uint16_t ink) {
  if (!intersects(y,y+h-1)) return;
  r=low(r,low(w,h)/2);
  drawFastHLine(x+r,y,w-2*r,ink); drawFastHLine(x+r,y+h-1,w-2*r,ink);
  drawFastVLine(x,y+r,h-2*r,ink); drawFastVLine(x+w-1,y+r,h-2*r,ink);
  for(int d=0;d<=r;d++) {
    int offset=edge(r,d);
    for(int s=-1;s<=1;s+=2) for(int t=-1;t<=1;t+=2) {
      int a=x+(s<0?r:w-r-1), b=y+(t<0?r:h-r-1);
      drawPixel(a+s*d,b+t*offset,ink); drawPixel(a+s*offset,b+t*d,ink);
    }
  }
}
void Canvas::fillEllipse(int x,int y,int rx,int ry,uint16_t ink) {
  if (ry==0) {drawFastHLine(x-rx,y,2*rx+1,ink);return;}
  for(int d=high(top()-y,-ry);d<=low(ry,bottom()-y);d++) {
    int a=int(sqrtf(float(ry*ry-d*d))*rx/ry+.5f);
    drawFastHLine(x-a,y+d,a*2+1,ink);
  }
}
void Canvas::drawEllipse(int x,int y,int rx,int ry,uint16_t ink) {
  if (!intersects(y-ry,y+ry)) return;
  if (!rx||!ry) {fillEllipse(x,y,rx,ry,ink);return;}
  for(int d=0;d<=ry;d++) {
    int a=int(sqrtf(float(ry*ry-d*d))*rx/ry+.5f);
    for(int s=-1;s<=1;s+=2){drawPixel(x+s*a,y+d,ink);drawPixel(x+s*a,y-d,ink);}
  }
  for(int d=0;d<=rx;d++) {
    int a=int(sqrtf(float(rx*rx-d*d))*ry/rx+.5f);
    for(int s=-1;s<=1;s+=2){drawPixel(x+s*d,y+a,ink);drawPixel(x+s*d,y-a,ink);}
  }
}
void Canvas::fillTriangle(int x,int y,int x1,int y1,int x2,int y2,uint16_t ink) {
  if(y1<y){exchange(x,x1);exchange(y,y1);}
  if(y2<y){exchange(x,x2);exchange(y,y2);}
  if(y2<y1){exchange(x1,x2);exchange(y1,y2);}
  if(y2==y){drawFastHLine(low(x,low(x1,x2)),y,high(x,high(x1,x2))-low(x,low(x1,x2))+1,ink);return;}
  for(int j=high(y,top());j<=low(y2,bottom());++j) {
    int a=x+(x2-x)*(j-y)/(y2-y);
    int b=(j<y1 || y1==y2) ? x+(x1-x)*(j-y)/(y1-y) : x1+(x2-x1)*(j-y1)/(y2-y1);
    drawFastHLine(low(a,b),j,abs(a-b)+1,ink);
  }
}
void Canvas::text(int x,int y,const char* s,uint16_t ink,int scale,int maxWidth) {
  if(!intersects(y,y+8*scale-1))return;
  int n=maxWidth/(6*scale);
  for(int i=0;s[i]&&i<n;i++,x+=6*scale) {
    unsigned char ch=(i==n-1&&s[i+1])?'~':s[i];
    for(int col=0;col<5;col++) {
      uint8_t v=font[ch*5+col];
      for(int row=0;v;row++,v>>=1) if(v&1)
        fillRect(x+col*scale,y+row*scale,scale,scale,ink);
    }
  }
}
void Canvas::centered(int x,int y,const char* s,uint16_t ink,int scale,int maxWidth) {
  int count=low(int(strlen(s)),maxWidth/(6*scale));
  text(x-count*3*scale,y,s,ink,scale,maxWidth);
}
