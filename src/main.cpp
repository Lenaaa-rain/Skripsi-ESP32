#include <ESP32Servo.h>

// ================== PIN DEFINISI ==================
const int rainPin     = 34;     // Raindrop Sensor (Analog)
const int trigPin     = 26;     // Ultrasonic Trigger
const int echoPin     = 25;     // Ultrasonic Echo
const int servoPin    = 13;     // Servo
const int buzzerPin   = 27;     // Active Buzzer (Logika Terbalik)

Servo myServo;

// ================== VARIABEL GLOBAL ==================
float rainIntensity = 0.0;
float waterLevel    = 0.0;
float gatePosition  = 90.0;

bool buzzerActive = false;

// ================== FUNGSI MEMBERSHIP FUZZY TSUKAMOTO ==================
float muRainLow(float x) {
  if (x <= 0) return 1.0;
  if (x < 50) return (50 - x) / 50.0;
  return 0.0;
}
float muRainMedium(float x) {
  if (x < 30 || x > 70) return 0.0;
  if (x <= 50) return (x - 30) / 20.0;
  return (70 - x) / 20.0;
}
float muRainHigh(float x) {
  if (x <= 50) return 0.0;
  if (x < 100) return (x - 50) / 50.0;
  return 1.0;
}

float muWaterLow(float x) {
  if (x <= 0) return 1.0;
  if (x < 15) return (15 - x) / 15.0;
  return 0.0;
}
float muWaterMedium(float x) {
  if (x < 10 || x > 30) return 0.0;
  if (x <= 20) return (x - 10) / 10.0;
  return (30 - x) / 10.0;
}
float muWaterHigh(float x) {
  if (x <= 25) return 0.0;
  if (x < 40) return (x - 25) / 15.0;
  return 1.0;
}

float fuzzyTsukamoto(float rain, float water) {
  float alpha[9] = {0};
  float z[9]     = {0};

  alpha[0] = min(muRainLow(rain), muWaterLow(water));      z[0] = 180;
  alpha[1] = min(muRainLow(rain), muWaterMedium(water));   z[1] = 120;
  alpha[2] = min(muRainLow(rain), muWaterHigh(water));     z[2] = 60;
  alpha[3] = min(muRainMedium(rain), muWaterLow(water));   z[3] = 150;
  alpha[4] = min(muRainMedium(rain), muWaterMedium(water)); z[4] = 90;
  alpha[5] = min(muRainMedium(rain), muWaterHigh(water));   z[5] = 30;
  alpha[6] = min(muRainHigh(rain), muWaterLow(water));     z[6] = 110;
  alpha[7] = min(muRainHigh(rain), muWaterMedium(water));  z[7] = 50;
  alpha[8] = min(muRainHigh(rain), muWaterHigh(water));    z[8] = 0;

  float numerator = 0.0, denominator = 0.0;
  for (int i = 0; i < 9; i++) {
    numerator   += alpha[i] * z[i];
    denominator += alpha[i];
  }
  return (denominator == 0) ? 90 : numerator / denominator;
}

// ================== BACA ULTRASONIC ==================
float readWaterLevel() {
  float sum = 0.0;
  for (int i = 0; i < 5; i++) {
    digitalWrite(trigPin, LOW);
    delayMicroseconds(2);
    digitalWrite(trigPin, HIGH);
    delayMicroseconds(10);
    digitalWrite(trigPin, LOW);

    long duration = pulseIn(echoPin, HIGH, 30000);
    float distance = duration * 0.034 / 2.0;

    float maxHeight = 45.0;        // ← Ubah sesuai jarak mounting sensor ultrasonic Anda
    float level = maxHeight - distance;

    if (level < 0) level = 0;
    if (level > maxHeight) level = maxHeight;

    sum += level;
    delay(50);
  }
  return sum / 5.0;
}

// ================== BUZZER BEEP (Logika Terbalik - Active Buzzer) ==================
void buzzerBeep() {
  for (int i = 0; i < 3; i++) {
    digitalWrite(buzzerPin, LOW);    // LOW = NYALA (karena logika terbalik)
    delay(250);
    digitalWrite(buzzerPin, HIGH);   // HIGH = MATI
    delay(150);
  }
}

// ================== SETUP ==================
void setup() {
  Serial.begin(115200);
  
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  pinMode(buzzerPin, OUTPUT);
  digitalWrite(buzzerPin, HIGH);     // HIGH = Buzzer MATI saat awal (logika terbalik)

  myServo.attach(servoPin, 500, 2400);
  myServo.write(90);

  Serial.println("=== Prototype Manajemen Sistem Pintu Air Otomatis ===");
  Serial.println("Fuzzy Logic Tsukamoto - ESP32");
  Serial.println("Active Buzzer (Logika Terbalik: LOW = NYALA)\n");
}

// ================== LOOP ==================
void loop() {
  rainIntensity = map(analogRead(rainPin), 0, 4095, 100, 0);
  waterLevel    = readWaterLevel();
  gatePosition  = fuzzyTsukamoto(rainIntensity, waterLevel);

  myServo.write((int)gatePosition);

  // ================== LOGIKA BUZZER ==================
  if (waterLevel >= 40.0) {
    if (!buzzerActive) {
      buzzerBeep();
      buzzerActive = true;
      Serial.println("   >>> BAHAYA BANJIR! Ketinggian Air >= 40 cm - BUZZER AKTIF");
    }
  } 
  else if (waterLevel < 38.0) {        // Hysteresis
    if (buzzerActive) {
      digitalWrite(buzzerPin, HIGH);   // HIGH = Buzzer MATI
      buzzerActive = false;
      Serial.println("   >>> Kondisi aman - Buzzer dimatikan");
    }
  }

  // Tampilan Serial Monitor
  Serial.print("Hujan: "); Serial.print(rainIntensity, 1);
  Serial.print("%  |  Air: "); Serial.print(waterLevel, 1);
  Serial.print(" cm  |  Gate: "); Serial.print((int)gatePosition);
  Serial.print("°");

  if (waterLevel >= 40.0) Serial.print("  → BAHAYA BANJIR!");
  Serial.println();

  delay(1500);
}