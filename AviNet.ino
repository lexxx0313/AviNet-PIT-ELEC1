// =====================================================================
// AviNet - IoT automated feeding and watering system (ESP32)
// Sensors : 2x HC-SR04 (feed level, water level), DHT11 (temp/humidity)
// Actuators: 2x SG90 servo (feed gates), 2-channel relay (water pumps)
// App     : Blynk
// =====================================================================

// ---------- 1 & 2. CREDENTIALS ----------
// Copy secrets.example.h to secrets.h and fill in your own values.
// secrets.h is ignored by Git so your passwords are never uploaded.
#include "secrets.h"

#define BLYNK_PRINT Serial

#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include "DHT.h"
#include <ESP32Servo.h>

// ---------- 3. PINS ----------
const int STATUS_LED = 2;      // onboard LED, ON when connected to Blynk

const int TRIG_FEED  = 5;
const int ECHO_FEED  = 18;     // through 1k + 2k divider
const int TRIG_WATER = 19;
const int ECHO_WATER = 21;     // through 1k + 2k divider

#define DHTPIN 4
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

const int SERVO_A_PIN = 22;    // feed gate
const int SERVO_B_PIN = 23;    // second gate
Servo gateA;
Servo gateB;
const int GATE_CLOSED = 0;     // degrees
const int GATE_OPEN   = 90;    // degrees, adjust to your gate
const unsigned long FEED_MS = 1000;   // how long the gate stays open

// Relay module is active-LOW (LOW = pump ON)
const int RELAY1_PIN = 25;     // pump 1
const int RELAY2_PIN = 26;     // pump 2
const int RELAY_ON   = LOW;
const int RELAY_OFF  = HIGH;
const unsigned long PUMP_MS = 3000;   // how long a pump runs

// ---------- 4. CONTAINER CALIBRATION (measure with a ruler) ----------
// Distance from sensor to the surface, in cm.
const float FEED_FULL_CM   = 4.0;
const float FEED_EMPTY_CM  = 20.0;
const float WATER_FULL_CM  = 4.0;
const float WATER_EMPTY_CM = 18.0;

// Pump safety: do not run the pumps if the water is too low
const bool  DRY_RUN_GUARD  = true;
const int   WATER_MIN_PCT  = 10;

// ---------- 5. STATE ----------
float temperature = 0;
float humidity = 0;
int feedPct = -1;              // -1 = no valid reading yet
int waterPct = -1;

unsigned long gateACloseAt = 0, gateBCloseAt = 0;
unsigned long pump1OffAt = 0, pump2OffAt = 0;
bool gateAOpen = false, gateBOpen = false;
bool pump1On = false, pump2On = false;
unsigned long lastBlynkTry = 0;

BlynkTimer timer;

// ---------- 6. HELPERS ----------
float readCm(int trig, int echo) {
  digitalWrite(trig, LOW);  delayMicroseconds(2);
  digitalWrite(trig, HIGH); delayMicroseconds(10);
  digitalWrite(trig, LOW);
  long duration = pulseIn(echo, HIGH, 30000);
  return duration * 0.0343 / 2;
}

int toPercent(float cm, float fullCm, float emptyCm) {
  float p = (emptyCm - cm) / (emptyCm - fullCm) * 100.0;
  return constrain((int)p, 0, 100);
}

// Non-blocking: start now, the loop closes/stops it on time
void openGateA() {
  gateA.write(GATE_OPEN);
  gateAOpen = true;
  gateACloseAt = millis() + FEED_MS;
  Serial.println("Gate A OPEN");
}

void openGateB() {
  gateB.write(GATE_OPEN);
  gateBOpen = true;
  gateBCloseAt = millis() + FEED_MS;
  Serial.println("Gate B OPEN");
}

bool pumpAllowed() {
  if (!DRY_RUN_GUARD) return true;
  if (waterPct >= 0 && waterPct < WATER_MIN_PCT) {
    Serial.println("Pump blocked: water level too low");
    return false;
  }
  return true;
}

void startPump1() {
  if (!pumpAllowed()) return;
  digitalWrite(RELAY1_PIN, RELAY_ON);
  pump1On = true;
  pump1OffAt = millis() + PUMP_MS;
  Serial.println("Pump 1 ON");
}

void startPump2() {
  if (!pumpAllowed()) return;
  digitalWrite(RELAY2_PIN, RELAY_ON);
  pump2On = true;
  pump2OffAt = millis() + PUMP_MS;
  Serial.println("Pump 2 ON");
}

void updateActuators() {
  unsigned long now = millis();
  if (gateAOpen && now >= gateACloseAt) {
    gateA.write(GATE_CLOSED);
    gateAOpen = false;
    Serial.println("Gate A CLOSED");
  }
  if (gateBOpen && now >= gateBCloseAt) {
    gateB.write(GATE_CLOSED);
    gateBOpen = false;
    Serial.println("Gate B CLOSED");
  }
  if (pump1On && now >= pump1OffAt) {
    digitalWrite(RELAY1_PIN, RELAY_OFF);
    pump1On = false;
    Serial.println("Pump 1 OFF");
  }
  if (pump2On && now >= pump2OffAt) {
    digitalWrite(RELAY2_PIN, RELAY_OFF);
    pump2On = false;
    Serial.println("Pump 2 OFF");
  }
}

// ---------- 7. BLYNK CONTROLS ----------
// V0 = Feed button (servo A), V1 = Water button (pump 1)
BLYNK_WRITE(V0) {
  if (param.asInt() == 1) {
    openGateA();
    Blynk.virtualWrite(V0, 0);
  }
}

BLYNK_WRITE(V1) {
  if (param.asInt() == 1) {
    startPump1();
    Blynk.virtualWrite(V1, 0);
  }
}

BLYNK_CONNECTED() {
  Serial.println("Connected to Blynk Cloud!");
  Blynk.virtualWrite(V0, 0);
  Blynk.virtualWrite(V1, 0);
}

// ---------- 8. SENSOR READING + UPLOAD (every 2.5 s) ----------
void readAndSendSensors() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  if (!isnan(h) && !isnan(t)) {
    humidity = h;
    temperature = t;
  }

  float feed = readCm(TRIG_FEED, ECHO_FEED);
  delay(60);
  float water = readCm(TRIG_WATER, ECHO_WATER);

  // 0 cm means no echo came back, so keep the previous valid level
  if (feed > 0)  feedPct  = toPercent(feed,  FEED_FULL_CM,  FEED_EMPTY_CM);
  if (water > 0) waterPct = toPercent(water, WATER_FULL_CM, WATER_EMPTY_CM);

  Serial.print("Feed: ");   Serial.print(feed);
  Serial.print(" cm (");    Serial.print(feedPct);
  Serial.print("%) | Water: "); Serial.print(water);
  Serial.print(" cm (");    Serial.print(waterPct);
  Serial.print("%) | Temp: "); Serial.print(temperature);
  Serial.print(" C | Humidity: "); Serial.print(humidity);
  Serial.print(" % | WiFi: ");
  Serial.print(WiFi.status() == WL_CONNECTED ? "OK" : "NO");
  Serial.print(" | Blynk: ");
  Serial.println(Blynk.connected() ? "OK" : "NO");

  if (Blynk.connected()) {
    if (feedPct >= 0)  Blynk.virtualWrite(V2, feedPct);
    if (waterPct >= 0) Blynk.virtualWrite(V3, waterPct);
    String env = String(temperature, 1) + " C / " + String(humidity, 0) + "%";
    Blynk.virtualWrite(V4, env);
  }
}

// ---------- 9. SETUP & LOOP ----------
void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("Starting AviNet...");

  // Relays OFF before they become outputs, so pumps don't start at boot
  digitalWrite(RELAY1_PIN, RELAY_OFF);
  digitalWrite(RELAY2_PIN, RELAY_OFF);
  pinMode(RELAY1_PIN, OUTPUT);
  pinMode(RELAY2_PIN, OUTPUT);
  digitalWrite(RELAY1_PIN, RELAY_OFF);
  digitalWrite(RELAY2_PIN, RELAY_OFF);

  pinMode(STATUS_LED, OUTPUT);
  digitalWrite(STATUS_LED, LOW);

  pinMode(TRIG_FEED, OUTPUT);
  pinMode(ECHO_FEED, INPUT);
  pinMode(TRIG_WATER, OUTPUT);
  pinMode(ECHO_WATER, INPUT);

  dht.begin();

  gateA.attach(SERVO_A_PIN, 500, 2400);
  gateB.attach(SERVO_B_PIN, 500, 2400);
  gateA.write(GATE_CLOSED);
  gateB.write(GATE_CLOSED);

  // Non-blocking connection: sensors and Serial keep working without Wi-Fi
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, pass);
  Blynk.config(BLYNK_AUTH_TOKEN);

  timer.setInterval(2500L, readAndSendSensors);
  Serial.println("Ready. Serial: 1/2 = servo A/B, 3/4 = pump 1/2");
}

void loop() {
  if (WiFi.status() == WL_CONNECTED) {
    if (Blynk.connected()) {
      Blynk.run();
    } else if (millis() - lastBlynkTry > 10000) {
      lastBlynkTry = millis();
      Serial.println("Connecting to Blynk...");
      Blynk.connect(3000);
    }
  }

  timer.run();
  updateActuators();

  digitalWrite(STATUS_LED, Blynk.connected() ? HIGH : LOW);

  if (Serial.available()) {
    char c = Serial.read();
    if (c == '1') openGateA();
    if (c == '2') openGateB();
    if (c == '3') startPump1();
    if (c == '4') startPump2();
  }
}
