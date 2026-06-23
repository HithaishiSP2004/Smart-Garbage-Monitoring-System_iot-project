/*
  SMART GARBAGE MONITORING - WITH BLYNK LIVE DASHBOARD
  ----------------------------------------------------------
  Builds on the accurate/filtered sensor logic (median filter +
  smoothing + hysteresis) and adds a live Blynk Cloud dashboard.

  BEFORE UPLOADING - fill in these 5 things:
    1. BLYNK_TEMPLATE_ID    (from Blynk template Info tab)
    2. BLYNK_TEMPLATE_NAME  (from Blynk template Info tab)
    3. BLYNK_AUTH_TOKEN     (from your Device's Device Info tab)
    4. WIFI_SSID
    5. WIFI_PASSWORD

  Datastreams used:
    V0 = Bin1 level (0-100)
    V1 = Bin2 level (0-100)
    V2 = Bin1 status (0 = OK, 1 = FULL)
    V3 = Bin2 status (0 = OK, 1 = FULL)

  WIRING (same as before):
    Bin 1: TRIG -> GPIO 5,  ECHO -> GPIO 18
    Bin 2: TRIG -> GPIO 19, ECHO -> GPIO 34
    Buzzer: GPIO 23
    LED1: R25, G26, B27    
    LED2: R14, G12, B13
    #define BLYNK_TEMPLATE_NAME "Smart Garbage Monitor"
*/




// ---------- BLYNK CREDENTIALS (must be defined BEFORE including Blynk headers) ----------
#define BLYNK_TEMPLATE_ID   "xxxxxxxxxxxxxxxxxx"
#define BLYNK_TEMPLATE_NAME "Smart Garbage Monitor"
#define BLYNK_AUTH_TOKEN    "xxxxxxxxxxxxxxxxxxxxxx"
#define BLYNK_PRINT Serial   // shows Blynk connection logs in Serial Monitor

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>

// ---------- WiFi ----------
char WIFI_SSID[]     = "xxxxxxxxxxxxxxx";
char WIFI_PASSWORD[] = "xxxxxxxxxxxxxxxxxxxxx";

// ---------- Calibration ----------
// These now act as FALLBACK values only - actual heights are
// auto-measured at startup (see calibrateBins() below), assuming
// bins are EMPTY when the ESP32 powers on / resets.
float BIN1_HEIGHT_CM = 9.0;
float BIN2_HEIGHT_CM = 9.0;

const float WARNING_ON  = 80.0;
const float WARNING_OFF = 70.0;

// ---------- Pins ----------
#define TRIG1 5
#define ECHO1 18
#define LED1_R 25
#define LED1_G 26
#define LED1_B 27

#define TRIG2 19
#define ECHO2 34
#define LED2_R 14
#define LED2_G 12
#define LED2_B 13

#define BUZZER_PIN 23
#define SAMPLES 9
const bool COMMON_ANODE = true;

const float EMA_ALPHA = 0.35;

float bin1Smooth = -1;
float bin2Smooth = -1;
bool bin1Full = false;
bool bin2Full = false;

unsigned long lastBuzzTime = 0;
bool buzzState = false;

BlynkTimer timer;

// ---------------- Single ping ----------------
long singlePing(int trigPin, int echoPin) {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  long duration = pulseIn(echoPin, HIGH, 30000);
  if (duration == 0) return -1;
  return duration * 0.0343 / 2;
}

// ---------------- Median-filtered distance ----------------
long getMedianDistance(int trigPin, int echoPin) {
  long readings[SAMPLES];
  int count = 0;

  for (int i = 0; i < SAMPLES; i++) {
    long d = singlePing(trigPin, echoPin);
    if (d > 0) {
      readings[count] = d;
      count++;
    }
    delay(15);
  }

  if (count == 0) return -1;

  for (int i = 0; i < count - 1; i++) {
    for (int j = 0; j < count - i - 1; j++) {
      if (readings[j] > readings[j + 1]) {
        long tmp = readings[j];
        readings[j] = readings[j + 1];
        readings[j + 1] = tmp;
      }
    }
  }

  return readings[count / 2];
}

float distanceToPercent(long distanceCM, float binHeight) {
  if (distanceCM < 0) return -1;
  float filledHeight = binHeight - distanceCM;
  float percent = (filledHeight / binHeight) * 100.0;
  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;
  return percent;
}

float smooth(float previous, float newValue) {
  if (previous < 0) return newValue;
  return (EMA_ALPHA * newValue) + ((1 - EMA_ALPHA) * previous);
}

// ---------------- LED control ----------------
void setLED(int rPin, int gPin, int bPin, bool r, bool g, bool b) {
  if (COMMON_ANODE) { r = !r; g = !g; b = !b; }
  digitalWrite(rPin, r ? HIGH : LOW);
  digitalWrite(gPin, g ? HIGH : LOW);
  digitalWrite(bPin, b ? HIGH : LOW);
}

void updateBinLED(float percent, bool isFull, int rPin, int gPin, int bPin) {
  if (percent < 0) {
    setLED(rPin, gPin, bPin, false, false, true);
  } else if (isFull) {
    setLED(rPin, gPin, bPin, true, false, false);
  } else if (percent >= 50) {
    setLED(rPin, gPin, bPin, true, true, false);
  } else {
    setLED(rPin, gPin, bPin, false, true, false);
  }
}

bool applyHysteresis(bool currentlyFull, float percent) {
  if (percent < 0) return currentlyFull;
  if (!currentlyFull && percent >= WARNING_ON) return true;
  if (currentlyFull && percent <= WARNING_OFF) return false;
  return currentlyFull;
}

// ---------------- Auto-calibration at startup ----------------
// Takes several median readings and averages them for a stable
// empty-bin baseline. Assumes bins are EMPTY at power-on.
void calibrateBins() {
  Serial.println("Auto-calibrating empty bin height... keep bins EMPTY now.");
  delay(1500); // settle time

  long sum1 = 0, sum2 = 0;
  int valid1 = 0, valid2 = 0;
  const int CAL_ROUNDS = 5;

  for (int i = 0; i < CAL_ROUNDS; i++) {
    long d1 = getMedianDistance(TRIG1, ECHO1);
    long d2 = getMedianDistance(TRIG2, ECHO2);
    if (d1 > 0) { sum1 += d1; valid1++; }
    if (d2 > 0) { sum2 += d2; valid2++; }
    delay(300);
  }

  if (valid1 > 0) BIN1_HEIGHT_CM = (float)sum1 / valid1;
  if (valid2 > 0) BIN2_HEIGHT_CM = (float)sum2 / valid2;

  Serial.print("Bin1 empty height set to: "); Serial.print(BIN1_HEIGHT_CM); Serial.println(" cm");
  Serial.print("Bin2 empty height set to: "); Serial.print(BIN2_HEIGHT_CM); Serial.println(" cm");
}

// ---------------- Reads sensors, updates LEDs/buzzer, sends to Blynk ----------------
void sensorUpdate() {
  long d1 = getMedianDistance(TRIG1, ECHO1);
  long d2 = getMedianDistance(TRIG2, ECHO2);

  float raw1 = distanceToPercent(d1, BIN1_HEIGHT_CM);
  float raw2 = distanceToPercent(d2, BIN2_HEIGHT_CM);

  bin1Smooth = smooth(bin1Smooth, raw1 < 0 ? bin1Smooth : raw1);
  bin2Smooth = smooth(bin2Smooth, raw2 < 0 ? bin2Smooth : raw2);

  bin1Full = applyHysteresis(bin1Full, bin1Smooth);
  bin2Full = applyHysteresis(bin2Full, bin2Smooth);

  updateBinLED(bin1Smooth, bin1Full, LED1_R, LED1_G, LED1_B);
  updateBinLED(bin2Smooth, bin2Full, LED2_R, LED2_G, LED2_B);

  bool anyFull = bin1Full || bin2Full;

  if (anyFull) {
    if (millis() - lastBuzzTime > 400) {
      buzzState = !buzzState;
      digitalWrite(BUZZER_PIN, buzzState ? HIGH : LOW);
      lastBuzzTime = millis();
    }
  } else {
    digitalWrite(BUZZER_PIN, LOW);
    buzzState = false;
  }

  // ---- Send live values to Blynk dashboard ----
  Blynk.virtualWrite(V0, (int)bin1Smooth);
  Blynk.virtualWrite(V1, (int)bin2Smooth);
  Blynk.virtualWrite(V2, bin1Full ? 1 : 0);
  Blynk.virtualWrite(V3, bin2Full ? 1 : 0);

  Serial.print("Bin1: "); Serial.print(bin1Smooth, 1); Serial.print("%");
  Serial.print(bin1Full ? " [FULL]" : "");
  Serial.print("   ||   Bin2: "); Serial.print(bin2Smooth, 1); Serial.print("%");
  Serial.println(bin2Full ? " [FULL]" : "");
}

void setup() {
  Serial.begin(115200);

  pinMode(TRIG1, OUTPUT); pinMode(ECHO1, INPUT);
  pinMode(TRIG2, OUTPUT); pinMode(ECHO2, INPUT);

  pinMode(LED1_R, OUTPUT); pinMode(LED1_G, OUTPUT); pinMode(LED1_B, OUTPUT);
  pinMode(LED2_R, OUTPUT); pinMode(LED2_G, OUTPUT); pinMode(LED2_B, OUTPUT);

  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  calibrateBins(); // measure actual empty-bin distance now, before going live

  Blynk.begin(BLYNK_AUTH_TOKEN, WIFI_SSID, WIFI_PASSWORD);

  // sends sensor data to Blynk + updates LEDs/buzzer every 2 seconds
  timer.setInterval(2000L, sensorUpdate);

  Serial.println("Smart Garbage Monitor - Blynk Mode Started");
}

void loop() {
  Blynk.run();
  timer.run();
}
