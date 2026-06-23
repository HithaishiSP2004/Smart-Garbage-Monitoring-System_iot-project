# 🗑️ Smart Garbage Monitoring System

> A real-time IoT system that monitors home garbage bin fill levels using ESP32 and ultrasonic sensors — with RGB LED alerts, buzzer alarm, and a live Blynk cloud dashboard.

---

## 📸 Demo

> *(Add your project photo or demo GIF here)*

---

## 📋 Table of Contents

- [Problem Statement](#-problem-statement)
- [Features](#-features)
- [Hardware Components](#-hardware-components)
- [Circuit Wiring](#-circuit-wiring)
- [Software & Libraries](#-software--libraries)
- [How It Works](#-how-it-works)
- [Blynk Dashboard Setup](#-blynk-dashboard-setup)
- [Getting Started](#-getting-started)
- [Calibration](#-calibration)
- [Serial Monitor Output](#-serial-monitor-output)
- [Future Improvements](#-future-improvements)
- [License](#-license)

---

## 🚨 Problem Statement

Traditional garbage bins give no indication of how full they are, leading to overflow, unhygienic conditions, and wasted time manually checking every bin. This system solves that by providing automated, real-time monitoring with instant alerts.

---

## ✅ Features

- 📡 Real-time fill level monitoring for **2 bins simultaneously**
- 🟢 **RGB LED** color indicators — Green / Yellow / Red per bin
- 🔔 **Buzzer alarm** triggers at 80% fill
- 📊 **Live Blynk cloud dashboard** accessible from any device
- 🔄 **Auto-calibration** at startup for accurate zero baseline
- 🧠 **Median filter + EMA smoothing + Hysteresis** for stable readings
- 📶 Works over WiFi — no extra hardware needed for dashboard

---

## 🔧 Hardware Components

| Component | Quantity |
|---|---|
| ESP32 Dev Board | 1 |
| HC-SR04 Ultrasonic Sensor | 2 |
| RGB LED (Common Anode) | 2 |
| Buzzer | 1 |
| Breadboard | 1 |
| Male-Female Jumper Wires | As needed |
| 220Ω Resistors | 6 (2 per LED, R/G/B legs) |

---

## 🔌 Circuit Wiring

### Bin 1 — Ultrasonic Sensor
| HC-SR04 Pin | ESP32 GPIO |
|---|---|
| VCC | 5V |
| GND | GND |
| TRIG | GPIO 5 |
| ECHO | GPIO 18 |

### Bin 2 — Ultrasonic Sensor
| HC-SR04 Pin | ESP32 GPIO |
|---|---|
| VCC | 5V |
| GND | GND |
| TRIG | GPIO 19 |
| ECHO | GPIO 34 |

### RGB LED 1 (Bin 1)
| LED Pin | ESP32 GPIO |
|---|---|
| R (via 220Ω) | GPIO 25 |
| G (via 220Ω) | GPIO 26 |
| B (via 220Ω) | GPIO 27 |
| Common (+) | 3.3V |

### RGB LED 2 (Bin 2)
| LED Pin | ESP32 GPIO |
|---|---|
| R (via 220Ω) | GPIO 14 |
| G (via 220Ω) | GPIO 12 |
| B (via 220Ω) | GPIO 13 |
| Common (+) | 3.3V |

### Buzzer
| Pin | ESP32 GPIO |
|---|---|
| + | GPIO 23 |
| - | GND |

---

## 💻 Software & Libraries

- **Arduino IDE** (v2.x recommended)
- **ESP32 Board Package** — install via Boards Manager
  - URL: `https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json`
- **Blynk Library** — install via Library Manager
  - Search: `Blynk` by Volodymyr Shymanskyy

---

## ⚙️ How It Works

```
Power ON
   │
   ▼
Auto-Calibrate empty bin height (5 rounds × median of 9 pings)
   │
   ▼
Every 2 seconds:
   ├── Take 9 ultrasonic pings per bin
   ├── Median filter  →  removes spike noise
   ├── EMA smoothing  →  removes jitter
   ├── Hysteresis     →  FULL ON at ≥80%, OFF at ≤70%
   │
   ├── Update RGB LED:
   │     Green  = 0–49%
   │     Yellow = 50–79%
   │     Red    = ≥80% (FULL)
   │
   ├── Buzzer beeps if any bin is FULL
   │
   └── Send to Blynk:
         V0 = Bin1 fill %
         V1 = Bin2 fill %
         V2 = Bin1 full flag (0/1)
         V3 = Bin2 full flag (0/1)
```

---

## 📱 Blynk Dashboard Setup

1. Go to [blynk.cloud](https://blynk.cloud) and create an account
2. Create a **New Template**
   - Name: `Smart Garbage Monitor`
   - Hardware: `ESP32`
   - Connection: `WiFi`
3. Add **Datastreams** (Virtual Pins):

| Name | Virtual Pin | Type | Range |
|---|---|---|---|
| Bin1 Level | V0 | Integer | 0–100 |
| Bin2 Level | V1 | Integer | 0–100 |
| Bin1 Status | V2 | Integer | 0–1 |
| Bin2 Status | V3 | Integer | 0–1 |

4. Build **Web Dashboard**:
   - Add 2× **Gauge** widgets → bind to V0 and V1
   - Add 2× **LED** widgets → bind to V2 and V3
5. Create a **New Device** from this template → copy the **Auth Token**
6. Fill in your credentials at the top of the sketch

---

## 🚀 Getting Started

1. **Clone this repo**
   ```bash
   git clone https://github.com/YOUR_USERNAME/smart-garbage-monitor.git
   ```

2. **Open** `smart_garbage_blynk.ino` in Arduino IDE

3. **Fill in your credentials** at the top of the file:
   ```cpp
   #define BLYNK_TEMPLATE_ID   "YOUR_TEMPLATE_ID"
   #define BLYNK_TEMPLATE_NAME "Smart Garbage Monitor"
   #define BLYNK_AUTH_TOKEN    "YOUR_AUTH_TOKEN"

   char WIFI_SSID[]     = "YOUR_WIFI_NAME";
   char WIFI_PASSWORD[] = "YOUR_WIFI_PASSWORD";
   ```

4. **Select your board**: Tools → Board → ESP32 Dev Module

5. **Upload** the sketch

6. Open **Serial Monitor** at `115200` baud to watch calibration + live readings

---

## 📐 Calibration

The system **auto-calibrates on every power-on** — no manual steps needed.

- At startup, the ESP32 takes 5 rounds of median-filtered pings per bin
- The average of those readings becomes the "empty bin" baseline for that session
- ⚠️ **Always power on with both bins empty** so calibration sets the correct zero point

---

## 🖥️ Serial Monitor Output

```
Auto-calibrating empty bin height... keep bins EMPTY now.
Bin1 empty height set to: 9.0 cm
Bin2 empty height set to: 9.0 cm
Smart Garbage Monitor - Blynk Mode Started

Bin1: 0.0%   ||   Bin2: 0.0%
Bin1: 23.5%  ||   Bin2: 0.0%
Bin1: 55.2%  ||   Bin2: 0.0%
Bin1: 82.1% [FULL]   ||   Bin2: 0.0%
```

---

## 🔮 Future Improvements

- [ ] GSM module for SMS alerts without WiFi
- [ ] Push notifications via Blynk mobile app
- [ ] Support for more bins (3–4) on a single ESP32
- [ ] Waterproof sensors for outdoor bins
- [ ] Data logging to track garbage generation patterns
- [ ] Solar-powered version for remote/outdoor deployment
- [ ] OLED display on the device itself for local readout

---

## 👤 Author

**Your Name**
- GitHub: [@your_username](https://github.com/your_username)

---

## 📄 License

This project is licensed under the MIT License — feel free to use, modify, and distribute it.

---

> Built with ❤️ using ESP32, HC-SR04, and Blynk Cloud
