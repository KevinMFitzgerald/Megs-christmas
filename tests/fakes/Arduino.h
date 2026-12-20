#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <algorithm>
#ifndef PROGMEM
#define PROGMEM
#endif
using TaskHandle_t = void*;
using portMUX_TYPE = int;
#define portMUX_INITIALIZER_UNLOCKED 0
inline size_t strlcpy(char* dst, const char* src, size_t n) {
  size_t len = strlen(src);
  if (n) {
    size_t count = len < n-1 ? len : n-1;
    memcpy(dst,src,count);
    dst[count] = 0;
  }
  return len;
}
#ifdef _WIN32
inline tm* localtime_r(const time_t* t, tm* out) {
  return localtime_s(out,t) ? nullptr : out;
}
#endif
template<class T> T constrain(T val, T lo, T hi) {
  return val < lo ? lo : val > hi ? hi : val;
}
