#pragma once

#include <Arduino.h>

#include "app_config.h"
#include "provider_types.h"

class WeatherManager {
 public:
  bool begin(const AppConfig& config);
  void update(uint32_t nowMs);
  void requestRefresh();
  void snapshot(WeatherSnapshot& destination);

 private:
  static void taskEntry(void* context);
  void runTask();
  bool fetchWeather(WeatherSnapshot& result);
  void loadCache();
  void saveCache(const WeatherSnapshot& value);

  const AppConfig* config_ = nullptr;
  WeatherSnapshot snapshot_;
  portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
  TaskHandle_t task_ = nullptr;
  uint32_t lastWriteEpoch_ = 0;
};
