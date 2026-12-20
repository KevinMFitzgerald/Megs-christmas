#pragma once
#include "canvas.h"
#include "pet_manager.h"
#include "weather_manager.h"

void drawMorrow(Canvas& c, int x, int y, const char* costume, const char* animation,
                PetMood mood, WeatherKind weather, bool sleeping, uint32_t ms,
                PetAction action, int reactionMs, bool reduced);
