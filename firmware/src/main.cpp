#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>
#include <time.h>
#include <sys/time.h>
#include <ArduinoJson.h>
#include <ArduinoWebsockets.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>   // SH1106 driver (replaces Adafruit_SSD1306)
#include "config.h"

// Keep the existing drawing code working without editing every call
#define SSD1306_WHITE SH110X_WHITE
#define SSD1306_BLACK SH110X_BLACK

using namespace websockets;

#ifndef OLED_RESET
#define OLED_RESET -1
#endif

Adafruit_SH1106G display(OLED_WIDTH, OLED_HEIGHT, &Wire, OLED_RESET);
WebsocketsClient wsClient;

String currentFace = "happy";
String currentMode = "face";
String currentMessage = "Hello! You are awesome.";
bool oledReady = false;
bool wsConnected = false;
unsigned long lastWsAttempt = 0;
unsigned long lastStatusSent = 0;
unsigned long lastFrame = 0;
unsigned long blinkStart = 0;
unsigned long nextBlink = 0;
bool isBlinking = false;

String websocketUrl;

void scheduleBlink() {
  nextBlink = millis() + random(3500, 7000);
}

void drawFace(const String &face) {
  display.clearDisplay();
  // Keep the OLED background off and light only the facial features.
  const uint16_t ink = SSD1306_WHITE;
  const unsigned long now = millis();
  const bool angry = face == "angry";
  const unsigned long shakePhase = now % 1800;
  const int shakeX = angry && shakePhase < 90 ? 1 : (angry && shakePhase >= 180 && shakePhase < 270 ? -1 : 0);
  const int x = 35 + shakeX, y = 2;
  const bool blinkNow = isBlinking && (now - blinkStart < 170);
  const bool sleepy = face == "sleepy";
  const bool excited = face == "excited";
  const bool surprised = face == "surprised";
  const bool sad = face == "sad";
  const bool love = face == "love";
  const bool neutral = face == "neutral";

  if (love) {
    // Pixel hearts built from chunky rectangles so the OLED and browser share a style.
    const int heartY = 23 + ((now / 600) % 2);
    auto heart = [&](int hx) {
      display.fillRect(hx + 1, heartY, 5, 4, ink);
      display.fillRect(hx + 9, heartY, 5, 4, ink);
      display.fillRect(hx, heartY + 3, 15, 4, ink);
      display.fillRect(hx + 2, heartY + 7, 11, 3, ink);
      display.fillRect(hx + 5, heartY + 10, 5, 3, ink);
    };
    heart(x + 7); heart(x + 36);
  } else if (excited) {
    auto star = [&](int starX, int starY) {
      display.fillRect(starX - 1, starY - 4, 3, 9, ink);
      display.fillRect(starX - 4, starY - 1, 9, 3, ink);
      display.drawPixel(starX - 3, starY - 3, ink);
      display.drawPixel(starX + 3, starY - 3, ink);
      display.drawPixel(starX - 3, starY + 3, ink);
      display.drawPixel(starX + 3, starY + 3, ink);
    };
    star(x + 16, y + 26);
    star(x + 42, y + 26);
  } else if (surprised) {
    const int eyeY = y + 17;
    const int eyeH = 16 + ((now / 450) % 2) * 2;
    display.fillRect(x + 11, eyeY, 10, eyeH, ink);
    display.fillRect(x + 37, eyeY, 10, eyeH, ink);
  } else if (angry) {
    display.fillRect(x + 11, y + 23, 10, 8, ink);
    display.fillRect(x + 37, y + 23, 10, 8, ink);
    display.fillRect(x + 9, y + 16, 14, 3, ink);
    display.fillRect(x + 35, y + 16, 14, 3, ink);
    display.drawLine(x + 9, y + 16, x + 22, y + 21, ink);
    display.drawLine(x + 49, y + 16, x + 36, y + 21, ink);
  } else if (sad) {
    display.fillRect(x + 11, y + 23, 10, 10, ink);
    display.fillRect(x + 37, y + 23, 10, 10, ink);
    display.drawLine(x + 10, y + 19, x + 22, y + 16, ink);
    display.drawLine(x + 36, y + 16, x + 48, y + 19, ink);
    // A small tear falls and resets, keeping the sad face readable between drops.
    const unsigned long tearPhase = now % 1500;
    if (tearPhase < 1050) {
      const int tearY = y + 27 + tearPhase / 175;
      display.drawPixel(x + 48, tearY, ink);
      display.fillRect(x + 48, tearY + 1, 2, 3, ink);
    }
  } else if (neutral) {
    display.drawLine(x + 10, y + 27, x + 16, y + 30, ink);
    display.drawLine(x + 16, y + 30, x + 22, y + 27, ink);
    display.fillRect(x + 37, y + 20, 11, 14, ink);
  } else {
    const int eyeY = (sleepy || blinkNow) ? y + 27 : y + 20;
    const int eyeH = (sleepy || blinkNow) ? 3 : 14;
    display.fillRect(x + 11, eyeY, 11, eyeH, ink);
    display.fillRect(x + 36, eyeY, 11, eyeH, ink);
  }

  // Small stepped mouth; each expression remains legible at 128x64.
  if (surprised) {
    const int mouthH = 9 + ((now / 450) % 2) * 2;
    display.fillRect(x + 25, y + 43, 9, mouthH, ink);
    display.fillRect(x + 28, y + 45, 3, mouthH - 4, SSD1306_BLACK);
  } else if (angry || sleepy) {
    display.fillRect(x + 22, y + (angry ? 46 : 47), 14, 3, ink);
    if (sleepy) {
      // Two staggered z's float upward in a loop.
      const unsigned long z1 = now % 2200;
      const unsigned long z2 = (now + 1100) % 2200;
      display.setTextColor(ink);
      display.setTextSize(1);
      if (z1 < 1050) {
        display.setCursor(x + 47, y + 14 - z1 / 175);
        display.print('z');
      }
      if (z2 < 1050) {
        display.setCursor(x + 41, y + 23 - z2 / 175);
        display.print('z');
      }
    }
  } else if (sad) {
    display.fillRect(x + 17, y + 47, 4, 4, ink);
    display.fillRect(x + 21, y + 44, 5, 3, ink);
    display.fillRect(x + 26, y + 42, 7, 3, ink);
    display.fillRect(x + 33, y + 44, 5, 3, ink);
    display.fillRect(x + 38, y + 47, 4, 4, ink);
  } else {
    const int smileY = y + 43 + ((now / 1000) % 2);
    display.fillRect(x + 17, smileY, 4, 4, ink);
    display.fillRect(x + 21, smileY + 4, 5, 3, ink);
    display.fillRect(x + 26, smileY + 6, 7, 3, ink);
    display.fillRect(x + 33, smileY + 4, 5, 3, ink);
    display.fillRect(x + 38, smileY, 4, 4, ink);
  }

  display.display();
}

void drawClock() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("MOODMATE  |  CLOCK");
  display.drawLine(0, 12, 127, 12, SSD1306_WHITE);

  struct tm timeInfo;
  char timeBuffer[8] = "--:--";
  char dateBuffer[24] = "Waiting for Wi-Fi";
  if (getLocalTime(&timeInfo, 5)) {
    strftime(timeBuffer, sizeof(timeBuffer), "%H:%M", &timeInfo);
    strftime(dateBuffer, sizeof(dateBuffer), "%a, %d %b %Y", &timeInfo);
  }

  display.setTextSize(3);
  int16_t x1, y1;
  uint16_t w, h;
  display.getTextBounds(timeBuffer, 0, 0, &x1, &y1, &w, &h);
  display.setCursor((OLED_WIDTH - w) / 2, 21);
  display.print(timeBuffer);

  display.setTextSize(1);
  display.getTextBounds(dateBuffer, 0, 0, &x1, &y1, &w, &h);
  display.setCursor((OLED_WIDTH - w) / 2, 55);
  display.print(dateBuffer);
  display.display();
}

void drawMessage() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("A MESSAGE FOR YOU");
  display.drawLine(0, 11, 127, 11, SSD1306_WHITE);

  String text = currentMessage;
  text.trim();
  if (text.length() == 0) text = "Hello!";
  const int maxChars = 21;
  int y = 19;
  while (text.length() > 0 && y <= 55) {
    int take = min((int)text.length(), maxChars);
    if (take < (int)text.length()) {
      int splitAt = text.lastIndexOf(' ', take);
      if (splitAt > 0) take = splitAt;
    }
    display.setCursor(0, y);
    display.print(text.substring(0, take));
    text = text.substring(take);
    text.trim();
    y += 12;
  }
  display.display();
}

void renderDisplay() {
  if (!oledReady) return;
  if (currentMode == "clock") {
    drawClock();
  } else if (currentMode == "message") {
    drawMessage();
  } else {
    if (millis() >= nextBlink && !isBlinking) {
      isBlinking = true;
      blinkStart = millis();
    }
    if (isBlinking && millis() - blinkStart >= 170) {
      isBlinking = false;
      scheduleBlink();
    }
    drawFace(currentFace);
  }
}

void sendDeviceStatus() {
  if (!wsClient.available()) return;
  JsonDocument doc;
  doc["type"] = "device_status";
  doc["status"] = "online";
  doc["face"] = currentFace;
  doc["mode"] = currentMode;
  doc["display_ready"] = oledReady;
  String json;
  serializeJson(doc, json);
  wsClient.send(json);
}

void handleWebSocketMessage(WebsocketsMessage message) {
  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, message.data());
  if (error) {
    Serial.println("Invalid JSON received from server");
    return;
  }

  String type = doc["type"] | "";
  if (type == "set_face") {
    String face = doc["face"] | "happy";
    const char *allowed[] = {"happy", "sad", "angry", "sleepy", "surprised", "excited", "love", "neutral"};
    bool valid = false;
    for (const char *item : allowed) if (face == item) valid = true;
    if (valid) {
      currentFace = face;
      currentMode = "face";
      isBlinking = false;
      scheduleBlink();
    }
  } else if (type == "set_mode") {
    String mode = doc["mode"] | "face";
    if (mode == "face" || mode == "clock" || mode == "message") {
      currentMode = mode;
    }
  } else if (type == "set_message") {
    String messageText = doc["message"] | "Hello!";
    messageText.replace("\r", " ");
    messageText.replace("\n", " ");
    if (messageText.length() > 84) messageText = messageText.substring(0, 84);
    currentMessage = messageText;
    currentMode = "message";
  }

  renderDisplay();
  sendDeviceStatus();
}

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to Wi-Fi");
  unsigned long started = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - started < 15000) {
    delay(300);
    Serial.print('.');
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Wi-Fi connected. ESP32 IP: ");
    Serial.println(WiFi.localIP());
    // Nepal time: UTC +5:45 = 20700 seconds.
    configTime(20700, 0, "pool.ntp.org", "time.google.com");
  } else {
    Serial.println("Wi-Fi not connected yet. The firmware will keep trying.");
  }
}

void connectWebSocket() {
  if (WiFi.status() != WL_CONNECTED) return;
  websocketUrl = String(SERVER_USE_TLS ? "wss://" : "ws://") + String(SERVER_HOST) +
    ":" + String(SERVER_PORT) + "/esp32";
  Serial.print("Connecting to Node.js: ");
  Serial.println(websocketUrl);
  bool connected;
#if SERVER_USE_TLS
  wsClient.setCACert(SERVER_CA_CERT);
  connected = wsClient.connectSecure(SERVER_HOST, SERVER_PORT, "/esp32");
#else
  connected = wsClient.connect(SERVER_HOST, SERVER_PORT, "/esp32");
#endif
  if (connected) {
    wsConnected = true;
    Serial.println("Connected to MoodMate WebSocket server");
    sendDeviceStatus();
  } else {
    wsConnected = false;
    Serial.println("WebSocket connection failed. Will retry.");
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  randomSeed(esp_random());

  Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN);
  Wire.setClock(100000);

  // SH1106 init: begin(i2c_address, reset)
  oledReady = display.begin(OLED_ADDRESS, true);
  if (!oledReady) {
    oledReady = display.begin(OLED_ADDRESS == 0x3C ? 0x3D : 0x3C, true);
  }

  if (oledReady) {
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(2);
    display.setCursor(12, 18);
    display.print("MoodMate");
    display.setTextSize(1);
    display.setCursor(26, 44);
    display.print("Starting up...");
    display.display();
    Serial.println("OLED detected.");
  } else {
    Serial.println("OLED not detected. Check I2C wiring, pin settings and OLED type.");
  }

  wsClient.onMessage(handleWebSocketMessage);
  scheduleBlink();
  connectWiFi();
  renderDisplay();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    wsConnected = false;
    static unsigned long lastWifiRetry = 0;
    if (millis() - lastWifiRetry > 8000) {
      lastWifiRetry = millis();
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    }
  } else {
    if (!wsClient.available() && millis() - lastWsAttempt > 5000) {
      lastWsAttempt = millis();
      connectWebSocket();
    }
    if (wsClient.available()) {
      wsClient.poll();
      wsConnected = true;
    } else {
      wsConnected = false;
    }
  }

  if (millis() - lastFrame > 90) {
    lastFrame = millis();
    renderDisplay();
  }

  if (wsConnected && millis() - lastStatusSent > 15000) {
    lastStatusSent = millis();
    sendDeviceStatus();
  }
  delay(5);
}
