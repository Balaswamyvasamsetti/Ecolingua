/*
 * EcoLingua AI - Complete ESP8266 Sensor Integration
 * 9 Sensors: BME280, MQ-135, LDR, Soil, Rain, MPU6050, PIR, HC-SR04, LM393
 * With CD4051 Multiplexer for analog sensors
 */

#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <Adafruit_BME280.h>
#include <MPU6050.h>
#include <NewPing.h>

// WiFi Configuration
const char* ssid = "Telugollu-4G";
const char* password = "cHEPPANu";
const char* serverURL = "http://192.168.29.48:5050/api/sensor-data";

// Pin Definitions
#define SDA_PIN D2
#define SCL_PIN D1
#define PIR_PIN D5
#define TRIG_PIN D6
#define ECHO_PIN D7
#define RAIN_DIGITAL_PIN D8

// CD4051 Multiplexer Pins
#define MUX_S0 D3
#define MUX_S1 D4
#define MUX_S2 D0
#define MUX_SIG A0

// Multiplexer Channels
#define MUX_MQ135 0      // Air quality
#define MUX_LDR 1        // Light sensor (LDR)
#define MUX_SOIL 2       // Soil moisture
#define MUX_SOUND 3      // Sound sensor (LM393)
#define MUX_RAIN 4       // Rain sensor analog

// Sensor Objects
Adafruit_BME280 bme;
MPU6050 mpu;
NewPing sonar(TRIG_PIN, ECHO_PIN, 400);
WiFiClient wifiClient;

// Timing
unsigned long lastSend = 0;
const unsigned long sendInterval = 10000; // 10 seconds

void setup() {
  Serial.begin(115200);
  Serial.println("\n\n=== EcoLingua AI - Complete Sensor System ===");
  
  // Initialize I2C
  Wire.begin(SDA_PIN, SCL_PIN);
  
  // Initialize multiplexer pins
  pinMode(MUX_S0, OUTPUT);
  pinMode(MUX_S1, OUTPUT);
  pinMode(MUX_S2, OUTPUT);
  
  // Initialize digital pins
  pinMode(PIR_PIN, INPUT);
  pinMode(RAIN_DIGITAL_PIN, INPUT);
  
  // Initialize BME280
  if (bme.begin(0x76)) {
    Serial.println("✅ BME280 initialized");
  } else {
    Serial.println("❌ BME280 failed");
  }
  
  // LDR doesn't need initialization
  Serial.println("✅ LDR ready (analog sensor)");
  
  // Initialize MPU6050
  mpu.initialize();
  if (mpu.testConnection()) {
    Serial.println("✅ MPU6050 initialized");
  } else {
    Serial.println("❌ MPU6050 failed");
  }
  
  // Connect WiFi
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\n✅ WiFi connected: " + WiFi.localIP().toString());
}

void loop() {
  if (millis() - lastSend >= sendInterval) {
    if (WiFi.status() == WL_CONNECTED) {
      sendSensorData();
      lastSend = millis();
    }
  }
  delay(100);
}

// Read multiplexer channel
int readMux(int channel) {
  digitalWrite(MUX_S0, bitRead(channel, 0));
  digitalWrite(MUX_S1, bitRead(channel, 1));
  digitalWrite(MUX_S2, bitRead(channel, 2));
  delay(10);
  return analogRead(MUX_SIG);
}

void sendSensorData() {
  Serial.println("\n--- Reading Sensors ---");
  
  // 1. BME280 - Temperature, Humidity, Pressure
  float temperature = bme.readTemperature();
  float humidity = bme.readHumidity();
  float pressure = bme.readPressure() / 100.0F;
  Serial.printf("BME280: %.1f°C, %.1f%%, %.1fhPa\n", temperature, humidity, pressure);
  
  // 2. LDR - Light Intensity
  int ldrRaw = readMux(MUX_LDR);
  float lux = map(ldrRaw, 0, 1023, 0, 65000);
  Serial.printf("LDR: %.0f lux\n", lux);
  
  // 3. MQ-135 - Air Quality (via multiplexer)
  int mq135Raw = readMux(MUX_MQ135);
  float airQuality = map(mq135Raw, 0, 1023, 0, 500);
  float co2 = map(mq135Raw, 0, 1023, 400, 2000);
  Serial.printf("MQ-135: AQ=%.0f, CO2=%.0f\n", airQuality, co2);
  
  // UV sensor removed
  
  // 5. Soil Moisture (via multiplexer)
  int soilRaw = readMux(MUX_SOIL);
  float soilMoisture = map(soilRaw, 0, 1023, 0, 100);
  Serial.printf("Soil: %.0f%%\n", soilMoisture);
  
  // 6. Rain Sensor (via multiplexer + digital)
  int rainRaw = readMux(MUX_RAIN);
  float rainfall = map(rainRaw, 0, 1023, 0, 100);
  bool rainDetected = !digitalRead(RAIN_DIGITAL_PIN);
  Serial.printf("Rain: %.0fmm, Detected=%d\n", rainfall, rainDetected);
  
  // 7. MPU6050 - Vibration/Seismic
  int16_t ax, ay, az;
  mpu.getAcceleration(&ax, &ay, &az);
  float vibration = sqrt(ax*ax + ay*ay + az*az) / 16384.0 * 100;
  float seismic = vibration / 10.0;
  Serial.printf("MPU6050: Vib=%.1f, Seismic=%.2f\n", vibration, seismic);
  
  // 8. PIR Motion Sensor
  bool motionDetected = digitalRead(PIR_PIN);
  Serial.printf("PIR: Motion=%d\n", motionDetected);
  
  // 9. HC-SR04 - Distance
  float distance = sonar.ping_cm();
  if (distance == 0) distance = 400; // Max range
  Serial.printf("HC-SR04: %.0fcm\n", distance);
  
  // 10. LM393 - Sound Detection (via multiplexer)
  int soundRaw = readMux(MUX_SOUND);
  float audioLevel = map(soundRaw, 0, 1023, 0, 100);
  bool soundDetected = soundRaw > 512; // Threshold
  Serial.printf("LM393: Level=%.0f, Detected=%d\n", audioLevel, soundDetected);
  
  // Create JSON payload
  StaticJsonDocument<1024> doc;
  doc["temperature"] = temperature;
  doc["humidity"] = humidity;
  doc["barometric_pressure"] = pressure;
  doc["light_intensity"] = lux;
  doc["air_quality_pm25"] = airQuality;
  doc["co2_level"] = co2;
  // UV index removed
  doc["soil_moisture"] = soilMoisture;
  doc["rainfall"] = rainfall;
  doc["vibration"] = vibration;
  doc["seismic_activity"] = seismic;
  doc["motion_detected"] = motionDetected;
  doc["distance_cm"] = distance;
  doc["audio_level"] = audioLevel;
  doc["sound_detected"] = soundDetected;
  doc["device_id"] = "ESP8266_Complete_001";
  doc["location"] = "Field_Station";
  
  String jsonString;
  serializeJson(doc, jsonString);
  
  // Send to server
  HTTPClient http;
  http.begin(wifiClient, serverURL);
  http.addHeader("Content-Type", "application/json");
  
  int httpCode = http.POST(jsonString);
  
  if (httpCode > 0) {
    Serial.printf("✅ Data sent! Response: %d\n", httpCode);
  } else {
    Serial.printf("❌ Send failed: %d\n", httpCode);
  }
  
  http.end();
}
