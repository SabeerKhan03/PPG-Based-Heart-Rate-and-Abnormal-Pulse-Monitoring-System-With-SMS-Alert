#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "MAX30105.h"
#include "heartRate.h"
#include <OneWire.h>
#include <DallasTemperature.h>
#include <SoftwareSerial.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 32
#define OLED_RESET -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

MAX30105 particleSensor;

const byte RATE_SIZE = 2;
byte rates[RATE_SIZE];
byte rateSpot = 0;

long lastBeat = 0;
float beatsPerMinute = 0;
int beatAvg = 0;

#define MAXWAVE 110
uint8_t waveform[MAXWAVE];
uint8_t waveIndex = 0;

const long FINGER_THRESHOLD = 100000;
bool fingerPresent = false;
unsigned long fingerPlacedAt = 0;

#define BUZZER_PIN 8
#define ONE_WIRE_BUS 3
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);

SoftwareSerial gsm(4, 5);
bool smsSent = false;
unsigned long lastTempCheck = 0;
const unsigned long TEMP_INTERVAL = 2000;

void sendSMS() {
  String phoneNumber = "+919346609675";
  String msg = "Heart rate or Temp abnormal";

  gsm.println("AT");
  delay(500);
  gsm.println("AT+CMGF=1");
  delay(500);
  gsm.print("AT+CMGS=\"");
  gsm.print(phoneNumber);
  gsm.println("\"");
  delay(500);
  gsm.print(msg);
  gsm.write(26);
  delay(5000);
}

void drawWave() {
  for (int i = 0; i < MAXWAVE - 1; i++) {
    display.drawLine( 
      i,
      waveform[i],
      i + 1,
      waveform[i + 1],
      SSD1306_WHITE);
  }
}

void resetBPM() {
  beatAvg = 0;
  beatsPerMinute = 0;
  lastBeat = millis();
  rateSpot = 0;
  for (byte i = 0; i < RATE_SIZE; i++) rates[i] = 0;
}

void setup() {
  Serial.begin(9600);
  gsm.begin(9600);
  Wire.begin();

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C))
    while (1)
      ;
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(20, 12);
  display.println("HEARTBEAT MONITOR");
  display.display();
  delay(1000);

  if (!particleSensor.begin(Wire, I2C_SPEED_STANDARD)) {
    display.clearDisplay();
    display.setCursor(0, 0);
    display.println("Sensor FAIL");
    display.display();
    while (1)
      ;
  }

  particleSensor.setup(
    0x3F,  // LED brightness
    4,     // Sample averaging
    2,     // Red + IR
    100,   // Sample rate
    411,   // Pulse width
    4096   // ADC range
  );
  particleSensor.setPulseAmplitudeIR(0x3F);
  particleSensor.setPulseAmplitudeRed(0x1F);
  particleSensor.setPulseAmplitudeGreen(0);

  for (byte i = 0; i < RATE_SIZE; i++) rates[i] = 0;

  sensors.begin();
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  Serial.println("Place finger on sensor");
}

void loop() {
  static float Temp = 0;

  // if (millis() - lastTempCheck > TEMP_INTERVAL) {
  sensors.requestTemperatures();
  Temp = sensors.getTempCByIndex(0);
  lastTempCheck = millis();

  // }

  long irValue = particleSensor.getIR();

  if (irValue > FINGER_THRESHOLD) {
    if (!fingerPresent) {
      fingerPresent = true;
      fingerPlacedAt = millis();
      resetBPM();
    }
    if (millis() - fingerPlacedAt < 200) return;
  } else {
    fingerPresent = false;
    display.clearDisplay();
    display.setCursor(20, 12);
    display.println("Place Finger");
    display.display();
    Serial.println("No finger");
    return;
  }

  if (checkForBeat(irValue)) {
    long now = millis();
    long delta = now - lastBeat;
    lastBeat = now;

    if (delta > 300 && delta < 2000) {
      beatsPerMinute = 60000.0 / delta;
      if (beatsPerMinute > 40 && beatsPerMinute < 180) {
        rates[rateSpot++] = (byte)beatsPerMinute;
        rateSpot %= RATE_SIZE;

        int sum = 0;
        for (byte i = 0; i < RATE_SIZE; i++) sum += rates[i];
        beatAvg = sum / RATE_SIZE;
      }
    }
  }

  if (Temp > 36 || (beatAvg > 100)) {
    if (!smsSent) sendSMS();
    digitalWrite(BUZZER_PIN, HIGH);
  } else {
    digitalWrite(BUZZER_PIN, LOW);
    smsSent = false;
  }

  int y = map(irValue % 4096, 0, 4095, SCREEN_HEIGHT - 1, 10);
  y = constrain(y, 10, SCREEN_HEIGHT - 1);
  waveform[waveIndex] = y;
  waveIndex = (waveIndex + 1) % MAXWAVE;

  display.clearDisplay();
  display.setCursor(0, 0);
  display.print("Temp: ");
  display.print(Temp);
  drawWave();
  display.display();

  String str = "a" + String(Temp) + "b" + String(beatsPerMinute) + "c";
  Serial.println(str);
}
