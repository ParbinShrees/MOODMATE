# MoodMate - ESP32-C3 OLED desk companion

MoodMate is a starter desk-robot project with:
- ESP32-C3 firmware written in C++ using PlatformIO.
- SSD1306 128x64 I2C OLED expressions and blink animation.
- Nepal local clock (NTP, UTC+05:45).
- Node.js + Express + WebSocket server.
- Mobile-friendly web controller for faces, modes, and custom messages.

## Important hardware assumption

This code is for a **4-pin I2C OLED** (usually VCC, GND, SDA, SCL). If your OLED has 7 pins, it is probably an SPI module and this firmware's display wiring/library setup must be changed.

The OLED pin printed as `SCK` can mean the clock line. On a 4-pin I2C module it is often the same function as `SCL`. On an SPI module, `SCK` is SPI clock, which is different. Count the pins and check the module marking before wiring.

## Wiring used by this starter project

| OLED | ESP32-C3 SuperMini |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SDA | GPIO0 |
| SCK / SCL | GPIO1 |

The GPIO choices are configurable in `firmware/include/config.h`. The C3 GPIO matrix allows I2C signals to be assigned to GPIO pins, but board pinouts differ. Use the exact GPIO numbers connected to your wires. Do not connect an OLED signal to 5V. Do not connect 5V to any ESP32 GPIO.

Most 4-pin SSD1306 modules use address `0x3C`; the firmware also tries `0x3D` if `0x3C` fails. If your module is SH1106 rather than SSD1306, this display driver may need to be changed.

## Step 1 - Prepare the Node.js server

Install Node.js LTS if it is not already installed.

Open VS Code terminal and run:

```powershell
cd MoodMate\backend
npm install
npm start
```

The server should display:

```text
MoodMate web app: http://localhost:3000
```

Keep this terminal running.

## Step 2 - Find your laptop's local Wi-Fi IP address

On Windows, open another terminal and run:

```powershell
ipconfig
```

Find the **IPv4 Address** under the Wi-Fi adapter, for example `192.168.1.100`.

If Windows Firewall asks whether Node.js can communicate on a network, allow it on your **Private network**. Do not expose this unauthenticated local controller to the public internet.

## Step 3 - Configure the ESP32-C3

Copy `firmware/include/config.local.h.example` to
`firmware/include/config.local.h`. For a local server, use your Wi-Fi details
and laptop IP:

```cpp
#define WIFI_SSID     "YOUR_WIFI_NAME"
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"
#define SERVER_HOST   "192.168.1.100"
#define SERVER_PORT   3000
#define SERVER_USE_TLS 0
```

Replace the Wi-Fi details and server host with your own values. The laptop and ESP32 must be on the same Wi-Fi network. Do not use `localhost` as the server host. The local settings file is ignored by Git so your Wi-Fi password is not uploaded.

Check these pins against your actual wires:

```cpp
#define OLED_SDA_PIN 0
#define OLED_SCL_PIN 1
```

If you physically wired OLED SDA to GPIO8 and OLED SCK/SCL to GPIO9, change the values to 8 and 9. Some SuperMini variants use these as their default I2C pins; GPIO8/GPIO9 can also have board-specific boot/LED functions, so if boot becomes unreliable use a different pair such as GPIO0/GPIO1 and rewire accordingly.

## Step 4 - Build and upload firmware

1. Install the **PlatformIO IDE** extension in VS Code.
2. Open the `MoodMate` folder in VS Code.
3. Open the PlatformIO project in the `firmware` folder (or open `firmware/platformio.ini`).
4. Connect the ESP32-C3 by USB.
5. In PlatformIO, select the correct COM port and run **Build**.
6. Run **Upload**.
7. Open the PlatformIO Serial Monitor at 115200 baud.

The OLED should briefly show `MoodMate - Starting up...` and then a happy face. Serial Monitor prints Wi-Fi and WebSocket connection status.

If upload fails, check the COM port. Some C3 boards need manual download mode: hold BOOT, tap RESET, release BOOT, then retry upload.

## Step 5 - Open the controller on your phone

Keep the Node server running. On your phone, connected to the same Wi-Fi, open:

```text
http://YOUR_LAPTOP_IPV4:3000
```

Example only: `http://192.168.1.100:3000`

Use the web page to choose Happy, Sad, Angry, Sleepy, Surprised, Excited, Love, or Calm; switch between Face, Clock, and Message; or type a custom message.

## Deploy the controller on Vercel and backend on Render

Vercel serves the static controller, while Render runs the persistent WebSocket
server. Both the browser and ESP32 connect to the Render backend.

1. In Render, create a Blueprint deployment from this repository and apply
   `render.yaml`. Wait for the `moodmate-backend` web service to become live.
   Render will give it an HTTPS URL, such as
   `https://moodmate-backend.onrender.com`.
2. In Vercel, set the project root directory to `backend/public` and redeploy.
   Set `window.MOODMATE_BACKEND_URL` in `config.js` to the Render HTTPS origin
   (no trailing slash), then push the change so Vercel redeploys the controller.
3. In `firmware/include/config.local.h`, set `SERVER_HOST` to the Render
   hostname only (no `https://`), `SERVER_PORT` to `443`, and `SERVER_USE_TLS`
   to `1`. Keep your Wi-Fi credentials in this ignored local file.
4. Build and upload the firmware again. Open
   `https://moodmate-2oz9.onrender.com/health`; `robotOnline` should become `true` after
   the ESP32 connects. The controller will then show **Robot online**.

The firmware verifies Render's TLS certificate using the included ISRG Root X1
certificate. If Render changes the certificate authority for its service
domain, update `SERVER_CA_CERT` in `config.h` to the correct trusted root CA.
The WebSocket backend has no login or authorization; anyone who can reach the
backend can send commands. Do not use it for a public, untrusted audience.

## Troubleshooting

- **Blank screen:** verify 3V3/GND, SDA/SCL wiring, GPIO definitions, I2C OLED type, and address. Power alone does not display a face; the ESP32 program must initialise the display.
- **OLED says SCK:** if it has four pins, SCK may be the I2C clock pin (SCL). If it has seven pins, it is likely SPI; stop and confirm the exact module before using this code.
- **Robot offline (local setup):** check Wi-Fi SSID/password, `SERVER_HOST`, Windows Firewall, and that both devices share the same network.
- **Robot offline (Vercel + Render):** check that `config.js` points at the Render HTTPS origin, the ESP32 uses the Render hostname on port 443 with TLS enabled, and the Render `/health` endpoint responds.
- **Phone page opens but does not control robot:** check the serial monitor for `Connected to MoodMate WebSocket server`.
- **Wrong display controller:** many modules are SSD1306, but some are SH1106. Confirm the controller marking or product listing.

## Supported commands

WebSocket JSON messages sent from the browser to Node.js and then ESP32:

```json
{"type":"set_face","face":"happy"}
{"type":"set_mode","mode":"clock"}
{"type":"set_message","message":"You are amazing!"}
```

There is no login or authorization. Local `ws://` connections are unencrypted;
hosted `wss://` connections use TLS, but anyone who can reach the backend can
still send commands. Do not expose it to an untrusted audience.

## Hosting note

This repository deploys the controller as static files on Vercel and runs its
Express WebSocket server as a Render web service. The static Vercel deployment
does not serve the `/client` or `/esp32` WebSocket endpoints. Keep both the
browser and ESP32 pointed at the same Render backend.
