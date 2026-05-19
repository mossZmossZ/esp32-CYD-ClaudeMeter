#pragma once
#include <TFT_eSPI.h>
#include "../backend_client.h"

void mainScreen_init(TFT_eSPI &tft);
void mainScreen_update(TFT_eSPI &tft, const UsageData &data);
void mainScreen_tick(TFT_eSPI &tft);   // call every loop() for animation
