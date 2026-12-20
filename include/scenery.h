#pragma once

#include "canvas.h"
#include "weather_manager.h"

// Draw a stripe of the shared world. Supply the same time to all stripes;
// no sprite state is mutated between passes. Palette and set are independent.
void drawScenery(Canvas& c, const char* palette, const char* props,
                 WeatherKind weather, bool night, uint32_t ms);
