#pragma once

// Backlight LEDC
#define BL_LEDC_CHANNEL  0
#define BL_LEDC_FREQ     5000
#define BL_LEDC_BITS     8

// RGB LED (active LOW)
#define LED_R  4
#define LED_G 16
#define LED_B 17

// Touch SPI
#define TOUCH_CS  33
#define TOUCH_IRQ 36

// NTP
#define NTP_SERVER   "time.google.com"
#define NTP_GMT_OFFSET_SEC   (7 * 3600)   // GMT+7
#define NTP_DAYLIGHT_OFFSET  0

// Polling interval
#define POLL_INTERVAL_MS  60000UL

// Device ID for backend registration
#define DEVICE_ID  "esp32-cyd-clawd"
