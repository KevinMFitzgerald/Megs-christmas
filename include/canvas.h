#pragma once
#include <stdint.h>

// Screen coordinates throughout. Only the current stripe exists in RAM.
constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return uint16_t(((r & 248) << 8) | ((g & 252) << 3) | (b >> 3));
}
uint16_t mixColor(uint16_t a, uint16_t b, uint8_t amount);

class Canvas {
 public:
  static constexpr int rows = 40;
  explicit Canvas(uint16_t* pixels) : pixels_(pixels) {}
  void moveTo(int y) { y0_ = y; }
  int top() const { return y0_; }
  int bottom() const { return y0_ + rows - 1; }
  bool intersects(int first, int last) const { return last >= top() && first <= bottom(); }
  void drawPixel(int x,int y,uint16_t ink) {
    if (unsigned(x)<320 && unsigned(y-y0_)<rows) pixels_[320*(y-y0_)+x]=ink;
  }
  void drawFastHLine(int x,int y,int w,uint16_t ink);
  void drawFastVLine(int x,int y,int h,uint16_t ink);
  void drawLine(int x,int y,int x1,int y1,uint16_t ink);
  void fillRect(int x,int y,int w,int h,uint16_t ink);
  void drawRect(int x,int y,int w,int h,uint16_t ink);
  void fillRoundRect(int x,int y,int w,int h,int r,uint16_t ink);
  void drawRoundRect(int x,int y,int w,int h,int r,uint16_t ink);
  void fillTriangle(int x,int y,int x1,int y1,int x2,int y2,uint16_t ink);
  void fillCircle(int x,int y,int r,uint16_t ink) { fillEllipse(x,y,r,r,ink); }
  void drawCircle(int x,int y,int r,uint16_t ink) { drawEllipse(x,y,r,r,ink); }
  void fillEllipse(int x,int y,int rx,int ry,uint16_t ink);
  void drawEllipse(int x,int y,int rx,int ry,uint16_t ink);
  void text(int x,int y,const char* s,uint16_t ink,int scale=1,int maxWidth=320);
  void centered(int x,int y,const char* s,uint16_t ink,int scale=1,int maxWidth=320);
  void tint(int x,int y,int w,int h,uint16_t ink,uint8_t amount);
 private:
  uint16_t* pixels_;
  int y0_=0;
};
