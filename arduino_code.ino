#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "MAX30105.h"
#include <OneWire.h>
#include <DallasTemperature.h>
#include <SoftwareSerial.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 32
#define OLED_RESET -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

MAX30105 particleSensor;

#define RATE_SIZE 8
byte rates[RATE_SIZE];
byte rateSpot = 0;

long lastBeat = 0;
float beatsPerMinute = 0;
int beatAvg = 0;

#define MAXWAVE 110
uint8_t waveform[MAXWAVE];
uint8_t waveIndex = 0;

const long FINGER_THRESHOLD = 20000;

bool fingerPresent = false;
unsigned long fingerPlacedAt = 0;

#define BUZZER_PIN 8
#define ONE_WIRE_BUS 3
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);

SoftwareSerial gsm(4, 5);
bool smsSent = false;

float filteredIR = 0;
long prevIR = 0;
bool rising = false;

void sendSMS() {
  gsm.println("AT");
  delay(500);
  gsm.println("AT+CMGF=1");
  delay(500);
  gsm.print("AT+CMGS=\"+919346609675\"\r");
  delay(500);
  gsm.print("Heart rate or Temp abnormal");
  gsm.write(26);
  delay(5000);
}

void drawWave() {
  for (int i = 0; i < MAXWAVE - 1; i++) {
    display.drawLine(i, waveform[i], i + 1, waveform[i + 1], SSD1306_WHITE);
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

  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  display.clearDisplay();
  display.setCursor(20, 12);
  display.println("HEART MONITOR");
  display.display();
  delay(1000);

  particleSensor.begin(Wire, I2C_SPEED_STANDARD);
  particleSensor.setup(0x3F, 2, 2, 100, 411, 4096);

  particleSensor.setPulseAmplitudeIR(0x2F);

  sensors.begin();

  pinMode(BUZZER_PIN, OUTPUT);
}

void loop() {
  sensors.requestTemperatures();
  float Temp = sensors.getTempCByIndex(0);

  long irRaw = particleSensor.getIR();

  filteredIR = 0.85 * filteredIR + 0.15 * irRaw;
  long irValue = (long)filteredIR;

  // Serial.print("IR: ");
  // Serial.println(irValue);

  if (irValue > FINGER_THRESHOLD) {

    if (irValue > prevIR) {
      rising = true;
    } else if (rising && irValue < prevIR) {
      long now = millis();
      long delta = now - lastBeat;
      lastBeat = now;

      if (delta > 300 && delta < 1500) {
        beatsPerMinute = 60000.0 / delta;

        rates[rateSpot++] = (byte)beatsPerMinute;
        rateSpot %= RATE_SIZE;

        int sum = 0;
        for (byte i = 0; i < RATE_SIZE; i++) sum += rates[i];
        beatAvg = sum / RATE_SIZE;

        // Serial.print(" Beat! BPM: ");
        // Serial.println(beatAvg);
      }

      rising = false;
    }

    prevIR = irValue;

  } else {
    display.clearDisplay();
    display.setCursor(20, 12);
    display.println("Place Finger");
    display.display();
    return;
  }

  if (Temp > 36 || beatAvg > 100) {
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

  delay(20);
  
  String str = "a" + String(Temp) + "b" + String(beatAvg) + "c";
  Serial.println(str);
}
