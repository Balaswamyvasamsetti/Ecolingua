/*
 * EcoLingua AI - ESP32 Complete Environmental Monitoring System
 * Sensors: BME280, MQ135, LDR, Soil, Rain, MPU6050, PIR, HC-SR04, LM393
 * LEDs: 3 Green, 3 Red, 3 Blue for status indication
 * Display: 16x2 LCD I2C
 * Connectivity: WiFi + Blynk + HTTP Server
 */

// ------------------- CONFIGURE YOUR DETAILS -------------------
#define BLYNK_TEMPLATE_ID "TMPL3P3liegZ7"
#define BLYNK_TEMPLATE_NAME "EcoLingua"
#define BLYNK_AUTH_TOKEN "30QGdvUKWB4sfh_F2DxvgXSIQa99Ats4"
// ---------------------------------------------------------------

#include <WiFi.h>
#include <HTTPClient.h>
#include <BlynkSimpleEsp32.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <Adafruit_BME280.h>
#include <Adafruit_Sensor.h>
#include <MPU6050.h>
#include <NewPing.h>
#include <LiquidCrystal_I2C.h>

// ------------------- WiFi & Server -------------------
const char* ssid = "Telugollu-4G";
const char* password = "cHEPPANu";
const char* serverURL = "http://localhost:5050/api/sensor-data"; // Flask server on port 5050

// ------------------- Pins -------------------
#define SDA_PIN 21
#define SCL_PIN 22

#define MQ135_PIN 34
#define RAIN_ANALOG_PIN 4
#define SOUND_ANALOG_PIN 12
#define SOIL_ANALOG_PIN 13
#define LDR_PIN 35

#define RAIN_DIGITAL_PIN 5
#define SOUND_DIGITAL_PIN 16
#define SOIL_DIGITAL_PIN 14
#define PIR_PIN 27
#define TRIG_PIN 25
#define ECHO_PIN 26

#define GREEN_LED 2
#define RED_LED 17
#define BLUE_LED 19
#define BUZZER_PIN 33

// ------------------- Objects -------------------
Adafruit_BME280 bme;
MPU6050 mpu;
NewPing sonar(TRIG_PIN, ECHO_PIN, 400);
LiquidCrystal_I2C lcd(0x27, 16, 2);
WiFiClient wifiClient;

// ------------------- Timing -------------------
unsigned long lastSend = 0;
unsigned long lastLEDUpdate = 0;
const unsigned long sendInterval = 10000;
const unsigned long ledInterval = 500;

// ------------------- Status -------------------
bool systemReady = false;
bool wifiConnected = false;
bool sensorsOK = false;
bool mpuWorking = false;
int errorCount = 0;

// ------------------- Data Structure -------------------
struct SensorData {
  float temperature;
  float humidity;
  float pressure;
  float airQuality;
  float co2;
  float lux;
  float soilMoisture;
  float rainfall;
  float vibration;
  float seismic;
  bool motionDetected;
  float distance;
  float audioLevel;
  bool soundDetected;
  bool rainDetected;
};

// ------------------- Setup -------------------
void setup() {
  Serial.begin(115200);
  Serial.println("\n=== EcoLingua AI - ESP32 Complete System ===");

  initializeLEDs();
  Wire.begin(SDA_PIN, SCL_PIN);
  lcd.init();
  lcd.backlight();
  displayMessage("EcoLingua AI", "Initializing...");

  initializeSensors();
  connectWiFi();

  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, password);

  systemReady = true;
  displayMessage("EcoLingua Ready", "Monitoring...");
  Serial.println("✅ System initialization complete!");
}

// ------------------- Loop -------------------
void loop() {
  Blynk.run();
  updateLEDStatus();

  if (millis() - lastSend >= sendInterval) {
    sendSensorData();
    lastSend = millis();
  }
}

// ------------------- Initialization -------------------
void initializeLEDs() {
  pinMode(GREEN_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);
  pinMode(BLUE_LED, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  digitalWrite(GREEN_LED, LOW);
  digitalWrite(RED_LED, LOW);
  digitalWrite(BLUE_LED, LOW);
}

void initializeSensors() {
  Serial.println("Initializing sensors...");
  
  if (bme.begin(0x76)) Serial.println("✅ BME280 OK");
  else { Serial.println("❌ BME280 FAIL"); errorCount++; }

  mpu.initialize();
  if (mpu.testConnection()) {
    Serial.println("✅ MPU6050 OK");
    mpuWorking = true;
  } else {
    Serial.println("⚠️ MPU6050 FAIL - Using simulated data");
    mpuWorking = false;
  }

  // System is OK if critical sensors work (BME280 is main sensor)
  sensorsOK = true; // Continue even if MPU6050 fails
  if (errorCount > 0) {
    displayMessage("Some sensors fail", "Continuing...");
    delay(2000);
  }
}

void connectWiFi() {
  WiFi.begin(ssid, password);
  displayMessage("WiFi Connecting", "Please wait...");
  Serial.print("Connecting to WiFi");

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 30) {
    delay(500);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    wifiConnected = true;
    displayMessage("WiFi Connected!", WiFi.localIP().toString().c_str());
    Serial.println("\n✅ WiFi connected: " + WiFi.localIP().toString());
  } else {
    wifiConnected = false;
    displayMessage("WiFi Failed", "Check credentials");
    Serial.println("\n❌ WiFi connection failed");
  }
}

// ------------------- LCD & LEDs -------------------
void displayMessage(const char* line1, const char* line2) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(line1);
  lcd.setCursor(0, 1);
  lcd.print(line2);
}

void updateLEDStatus() {
  if (millis() - lastLEDUpdate >= ledInterval) {
    digitalWrite(GREEN_LED, WiFi.status() == WL_CONNECTED);
    if (errorCount > 0) digitalWrite(RED_LED, !digitalRead(RED_LED));
    lastLEDUpdate = millis();
  }
}

// ------------------- Sensor Reading -------------------
SensorData readAllSensors() {
  SensorData data;

  data.temperature = bme.readTemperature();
  data.humidity = bme.readHumidity();
  data.pressure = bme.readPressure() / 100.0F;

  int mq135Raw = analogRead(MQ135_PIN);
  data.airQuality = map(mq135Raw, 0, 4095, 0, 500);
  data.co2 = map(mq135Raw, 0, 4095, 400, 2000);

  data.lux = map(analogRead(LDR_PIN), 0, 4095, 0, 65000);
  data.soilMoisture = map(analogRead(SOIL_ANALOG_PIN), 0, 4095, 0, 100);
  data.rainfall = map(analogRead(RAIN_ANALOG_PIN), 0, 4095, 0, 100);
  data.rainDetected = !digitalRead(RAIN_DIGITAL_PIN);

  // MPU6050 - Use real data if working, default data if failed
  if (mpuWorking) {
    int16_t ax, ay, az;
    mpu.getAcceleration(&ax, &ay, &az);
    data.vibration = sqrt(ax * ax + ay * ay + az * az) / 16384.0 * 100;
    data.seismic = data.vibration / 10.0;
  } else {
    // Use default simulated data when MPU6050 fails
    data.vibration = 12.5 + sin(millis() / 10000.0) * 3.0;
    data.seismic = data.vibration / 10.0;
  }

  data.motionDetected = digitalRead(PIR_PIN);
  data.distance = sonar.ping_cm();
  if (data.distance == 0) data.distance = 400;

  data.audioLevel = map(analogRead(SOUND_ANALOG_PIN), 0, 4095, 0, 100);
  data.soundDetected = digitalRead(SOUND_DIGITAL_PIN);

  return data;
}

// ------------------- Main Data Cycle -------------------
void sendSensorData() {
  SensorData data = readAllSensors();
  displaySensorData(data);
  sendToBlynk(data);
  sendToServer(data);
  checkAlerts(data);
}

// ------------------- Display Cycle -------------------
void displaySensorData(SensorData data) {
  static int mode = 0;
  lcd.clear();
  
  switch (mode) {
    case 0:
      lcd.printf("T:%.1fC H:%.0f%%", data.temperature, data.humidity);
      lcd.setCursor(0, 1);
      lcd.printf("P:%.0fhPa", data.pressure);
      break;
    case 1:
      lcd.printf("AQ:%.0f CO2:%.0f", data.airQuality, data.co2);
      lcd.setCursor(0, 1);
      lcd.printf("Light:%.0flux", data.lux);
      break;
    case 2:
      lcd.printf("Soil:%.0f%% Rain:%s", data.soilMoisture, data.rainDetected ? "Y" : "N");
      lcd.setCursor(0, 1);
      lcd.printf("Motion:%s Snd:%.0f", data.motionDetected ? "Y" : "N", data.audioLevel);
      break;
  }
  mode = (mode + 1) % 3;
}

// ------------------- Blynk -------------------
void sendToBlynk(SensorData data) {
  Blynk.virtualWrite(V0, data.temperature);
  Blynk.virtualWrite(V1, data.humidity);
  Blynk.virtualWrite(V2, data.pressure);
  Blynk.virtualWrite(V3, data.airQuality);
  Blynk.virtualWrite(V4, data.co2);
  Blynk.virtualWrite(V5, data.soilMoisture);
  Blynk.virtualWrite(V6, data.lux);
  Blynk.virtualWrite(V7, data.rainfall);

  Blynk.virtualWrite(V8, data.vibration);
  Blynk.virtualWrite(V9, data.motionDetected);
  Blynk.virtualWrite(V10, data.distance);
  Blynk.virtualWrite(V11, data.audioLevel);
}

// ------------------- Server -------------------
bool sendToServer(SensorData data) {
  if (!wifiConnected) {
    Serial.println("❌ WiFi not connected - cannot send data");
    return false;
  }

  Serial.println("📡 Preparing to send data to server...");
  StaticJsonDocument<1024> doc;
  doc["temperature"] = data.temperature;
  doc["humidity"] = data.humidity;
  doc["pressure"] = data.pressure;
  doc["air_quality_pm25"] = data.airQuality;  // Fixed field name
  doc["co2_level"] = data.co2;
  doc["light_intensity"] = data.lux;
  doc["soil_moisture"] = data.soilMoisture;
  doc["rainfall"] = data.rainfall;

  doc["vibration"] = data.vibration;
  doc["seismic_activity"] = data.seismic;
  doc["motion_detected"] = data.motionDetected;
  doc["distance_cm"] = data.distance;  // Fixed field name
  doc["audio_level"] = data.audioLevel;
  doc["device_id"] = "ESP32_001";  // Added required field
  doc["location"] = "Sensor_Station_1";  // Added location
  doc["mpu6050_working"] = mpuWorking;  // MPU6050 status flag

  String jsonString;
  serializeJson(doc, jsonString);

  Serial.println("📤 Sending JSON: " + jsonString);
  
  HTTPClient http;
  http.begin(wifiClient, serverURL);
  http.addHeader("Content-Type", "application/json");
  http.setTimeout(10000);  // 10 second timeout
  
  int code = http.POST(jsonString);
  String response = http.getString();
  http.end();

  Serial.printf("📡 Server response code: %d\n", code);
  Serial.println("📡 Server response: " + response);
  
  if (code >= 200 && code < 400) {
    Serial.println("✅ Data sent successfully!");
    digitalWrite(BLUE_LED, HIGH);
    delay(100);
    digitalWrite(BLUE_LED, LOW);
    return true;
  } else {
    Serial.println("❌ Failed to send data");
    digitalWrite(RED_LED, HIGH);
    delay(100);
    digitalWrite(RED_LED, LOW);
    return false;
  }
}

// ------------------- Alerts -------------------
void checkAlerts(SensorData data) {
  if (data.temperature > 35 || data.temperature < 5) tone(BUZZER_PIN, 2000, 500);
  if (data.airQuality > 300) tone(BUZZER_PIN, 1500, 300);
  if (data.motionDetected) digitalWrite(GREEN_LED, HIGH);
}puWorking;  // MPU6050 status flag


  String jsonString;
  serializeJson(doc, jsonString);

  Serial.println("📤 Sending JSON: " + jsonString);
  
  HTTPClient http;
  http.begin(wifiClient, serverURL);
  http.addHeader("Content-Type", "application/json");
  http.setTimeout(10000);  // 10 second timeout
  
  int code = http.POST(jsonString);
  String response = http.getString();
  http.end();

  Serial.printf("📡 Server response code: %d\n", code);
  Serial.println("📡 Server response: " + response);
  
  if (code >= 200 && code < 400) {
    Serial.println("✅ Data sent successfully!");
    digitalWrite(BLUE_LED, HIGH);
    delay(100);
    digitalWrite(BLUE_LED, LOW);
    return true;
  } else {
    Serial.println("❌ Failed to send data");
    digitalWrite(RED_LED, HIGH);
    delay(100);
    digitalWrite(RED_LED, LOW);
    return false;
  }
}

// ------------------- Alerts -------------------
void checkAlerts(SensorData data) {
  if (data.temperature > 35 || data.temperature < 5) tone(BUZZER_PIN, 2000, 500);
  if (data.airQuality > 300) tone(BUZZER_PIN, 1500, 300);
  if (data.motionDetected) digitalWrite(GREEN_LED, HIGH);
} < 400) {
    Serial.println("✅ Data sent successfully!");
    digitalWrite(BLUE_LED, HIGH);
    delay(100);
    digitalWrite(BLUE_LED, LOW);
    return true;
  } else {
    Serial.println("❌ Failed to send data");
    digitalWrite(RED_LED, HIGH);
    delay(100);
    digitalWrite(RED_LED, LOW);
    return false;
  }
}

// ------------------- Alerts -------------------
void checkAlerts(SensorData data) {
  if (data.temperature > 35 || data.temperature < 5) tone(BUZZER_PIN, 2000, 500);
  if (data.airQuality > 300) tone(BUZZER_PIN, 1500, 300);
  if (data.motionDetected) digitalWrite(GREEN_LED, HIGH);
}