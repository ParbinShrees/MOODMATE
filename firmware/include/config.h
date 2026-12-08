#pragma once

#if __has_include("config.local.h")
#include "config.local.h"
#endif

// -------------------- Wi-Fi settings --------------------
// Override these defaults in the ignored config.local.h file.
// The ESP32-C3 and the laptop running Node.js must use the same local network.
#ifndef WIFI_SSID
#define WIFI_SSID "YOUR_WIFI_NAME"
#endif
#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"
#endif

// Find your laptop's Wi-Fi IPv4 address using `ipconfig` on Windows.
// Do NOT use 127.0.0.1 or localhost here; the ESP32 is a different device.
#ifndef SERVER_HOST
#ifdef SERVER_IP
#define SERVER_HOST SERVER_IP
#else
#define SERVER_HOST "192.168.1.100"
#endif
#endif
#ifndef SERVER_PORT
#define SERVER_PORT 3000
#endif
#ifndef SERVER_USE_TLS
#define SERVER_USE_TLS 0
#endif

#if SERVER_USE_TLS
#ifndef SERVER_CA_CERT
#include "gts_root_r4.h"
#endif
#endif

// -------------------- OLED settings --------------------
// This starter project assumes a 4-pin I2C SSD1306 128x64 OLED.
// If you wired SDA to GPIO0 and SCK/SCL to GPIO1, leave these as they are.
// If you used different GPIO pins, change the numbers to match your wires.
#define OLED_SDA_PIN 0
#define OLED_SCL_PIN 1
#define OLED_WIDTH   128
#define OLED_HEIGHT  64
#define OLED_ADDRESS 0x3C

// Some OLED modules use address 0x3D instead of 0x3C.
// The firmware tries OLED_ADDRESS first, then the other common address.
