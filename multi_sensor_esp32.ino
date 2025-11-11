#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <Adafruit_BMP280.h>
#include <LiquidCrystal_I2C.h>

// --- WiFi Credentials ---
const char* ssid = "Telugollu-4G";
const char* password = "12345678";
const char* serverURL = "http://192.168.29.227:5050/api/sensor-data";

// --- Active Sensor Pins ---
const int lm393Pin = 34; // LM393 Sound Sensor (Analog)
const int pirPin = 26;   // PIR Motion Sensor (Digital)
const int soilPin = 32;  // Soil Moisture Sensor (Analog)
const int rainPin = 35;  // Rain Sensor (Analog)
const int trigPin = 5;   // Ultrasonic Trigger
const int echoPin = 18;  // Ultrasonic Echo
const int ldrPin = 33;   // LDR Sensor (Analog)
const int mq135Pin = 39; // MQ135 Air Quality Sensor (Analog)

// --- LED & Buzzer Pins ---
const int redLedPin = 2;   // Red LED - Threat/Danger
const int greenLedPin = 4; // Green LED - Safe/Normal
const int blueLedPin = 15; // Blue LED - Data Transmission
const int buzzerPin = 16;  // Buzzer - Alert Sound

// --- I2C Sensors ---
Adafruit_BMP280 bmp; // BMP280 sensor (I2C)
LiquidCrystal_I2C lcd(0x27, 20, 4); // LCD 20x4 (I2C address 0x27)

// --- Timing ---
unsigned long lastSend = 0;
const unsigned long sendInterval = 5000; // Send every 5 seconds

void setup() {
  Serial.begin(115200);
  Serial.println("\n=== LM393 + PIR + Soil + Rain + Ultrasonic + LDR + MQ135 + BMP280 + LCD -> EcoLingua ===");
  
  // Test MQ135 immediately
  Serial.println("\n--- MQ135 Initial Test ---");
  for(int i = 0; i < 3; i++) {
    int testRead = analogRead(25);
    Serial.printf("MQ135 Test %d: %d\n", i+1, testRead);
    delay(100);
  }
  
  // Initialize I2C
  Wire.begin();
  
  // Initialize BMP280
  if (!bmp.begin(0x76)) {
    Serial.println("❌ BMP280 not found!");
  } else {
    Serial.println("✅ BMP280 initialized");
  }
  
  // Initialize LCD
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("EcoLingua Starting..");
  delay(2000);
  lcd.clear();
  Serial.println("✅ LCD initialized");

  pinMode(lm393Pin, INPUT);
  pinMode(pirPin, INPUT);
  pinMode(soilPin, INPUT);
  pinMode(rainPin, INPUT);
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  pinMode(ldrPin, INPUT);
  pinMode(mq135Pin, INPUT);
  
  // Initialize LED & Buzzer pins
  pinMode(redLedPin, OUTPUT);
  pinMode(greenLedPin, OUTPUT);
  pinMode(blueLedPin, OUTPUT);
  pinMode(buzzerPin, OUTPUT);
  
  // Turn off all LEDs and buzzer initially
  digitalWrite(redLedPin, LOW);
  digitalWrite(greenLedPin, LOW);
  digitalWrite(blueLedPin, LOW);
  digitalWrite(buzzerPin, LOW);
  
  Serial.println("✅ LED & Buzzer system initialized");

  // --- Connect to WiFi ---
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("✅ WiFi connected!");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
}

void loop() {
  if (millis() - lastSend >= sendInterval) {
    sendSensorData();
    lastSend = millis();
  }
}

void sendSensorData() {
  // --- Read Sensors ---
  int lm393Raw = analogRead(lm393Pin);
  int soilRaw = analogRead(soilPin);
  int rainRaw = analogRead(rainPin);
  int ldrRaw = analogRead(ldrPin);
  
  // MQ135 - Read multiple times and average (like standalone code)
  int mq135Raw = 0;
  for(int i = 0; i < 5; i++) {
    mq135Raw += analogRead(mq135Pin);
    delay(2);
  }
  mq135Raw = mq135Raw / 5; // Average of 5 readings
  
  bool motionDetected = digitalRead(pirPin);
  float distance = measureDistance(); // Ultrasonic distance in cm

  // --- Process Data (Always show actual readings) ---
  // LM393 - Convert to dB scale
  float audioLevel = map(lm393Raw, 0, 4095, 30, 120); // 30-120 dB range
  float vibration = lm393Raw / 100.0; // Vibration scale
  
  // Soil - Better calibration (dry air = low reading, wet = high reading)
  float soilMoisturePercent = map(soilRaw, 4095, 0, 0, 100); // Reverse: high raw = low moisture
  
  // Rain - Better calibration (dry = high reading, wet = low reading)  
  float rainPercent = map(rainRaw, 4095, 0, 0, 100); // Reverse: high raw = no rain
  
  // Light - Keep current mapping
  float lightIntensity = map(ldrRaw, 4095, 0, 0, 100000);
  
  // MQ135 - Process for local display, send raw to frontend
  float airQualityProcessed = map(mq135Raw, 0, 4095, 0, 500); // PM2.5: 0-500 µg/m³
  float co2Processed = map(mq135Raw, 0, 4095, 400, 5000);     // CO2: 400-5000 ppm
  
  float airQuality = mq135Raw; // Send raw value (frontend will process)
  float co2Level = mq135Raw;   // Send raw value (frontend will process)
  
  float seismicActivity = vibration;

  // --- BMP280 Sensor Readings ---
  float temperature = bmp.readTemperature(); // Celsius
  float pressure = bmp.readPressure() / 100.0F; // hPa
  float altitude = bmp.readAltitude(1013.25); // meters

  // --- Serial Output ---
  Serial.println("\n--- Active Sensor Data ---");
  Serial.printf("LM393 - Audio: %.0f dB (Raw: %d), Vibration: %.2f\n", audioLevel, lm393Raw, vibration);
  Serial.printf("PIR - Motion: %s\n", motionDetected ? "DETECTED" : "NONE");
  Serial.printf("Soil Moisture: %.1f%% (Raw: %d) %s\n", soilMoisturePercent, soilRaw, soilRaw > 3000 ? "[DRY]" : "[WET]");
  Serial.printf("Rain Level: %.1f%% (Raw: %d) %s\n", rainPercent, rainRaw, rainRaw > 3000 ? "[NO RAIN]" : "[RAIN]");
  Serial.printf("Ultrasonic Distance: %.2f cm\n", distance);
  Serial.printf("LDR Light Intensity: %.0f lux (Raw: %d)\n", lightIntensity, ldrRaw);
  Serial.printf("MQ135 - Raw: %d → AQ: %.0f µg/m³, CO2: %.0f ppm %s\n", mq135Raw, airQualityProcessed, co2Processed, mq135Raw > 100 ? "[ACTIVE]" : "[CHECK WIRING]");
  
  // Debug: Test MQ135 pin directly
  int mq135Test = analogRead(mq135Pin);
  Serial.printf("MQ135 Debug - Direct read: %d\n", mq135Test);
  Serial.printf("BMP280 - Temp: %.1f°C, Pressure: %.1f hPa, Altitude: %.1f m\n", temperature, pressure, altitude);
  
  // --- Threat Detection & LED Control ---
  bool threatDetected = checkThreats(temperature, pressure, airQualityProcessed, co2Processed, distance, soilMoisturePercent);
  controlLEDs(threatDetected);
  
  // --- Update LCD Display ---
  updateLCD(temperature, pressure, airQualityProcessed, co2Processed, motionDetected, distance);

  // --- JSON Payload ---
  StaticJsonDocument<512> doc;
  doc["temperature"] = temperature;
  doc["pressure"] = pressure;
  doc["air_quality_pm25"] = airQuality;
  doc["co2_level"] = co2Level;
  doc["light_intensity"] = lightIntensity;
  doc["soil_moisture"] = soilMoisturePercent;
  doc["rainfall"] = rainPercent;
  doc["vibration"] = vibration;
  doc["seismic_activity"] = seismicActivity;
  doc["motion_detected"] = motionDetected;
  doc["distance_cm"] = distance;
  doc["audio_level"] = audioLevel;
  doc["device_id"] = "SOUND_MOTION_SOIL_RAIN_ULTRA_LDR_MQ135_BMP280_LCD_ESP32";
  doc["location"] = "Monitoring_Station";
  doc["mpu6050_working"] = false;

  // --- Convert to JSON String ---
  String jsonString;
  serializeJson(doc, jsonString);
  Serial.println("📤 Sending JSON: " + jsonString);

  // --- Blue LED: Data Transmission Indicator ---
  digitalWrite(blueLedPin, HIGH);
  
  // --- Send to Server ---
  HTTPClient http;
  WiFiClient wifiClient;
  http.begin(wifiClient, serverURL);
  http.addHeader("Content-Type", "application/json");
  http.setTimeout(10000);

  int responseCode = http.POST(jsonString);
  String response = http.getString();
  http.end();

  Serial.printf("📡 Response code: %d\n", responseCode);
  if (responseCode >= 200 && responseCode < 400) {
    Serial.println("✅ Data sent successfully!");
  } else {
    Serial.println("❌ Failed to send data!");
  }
  
  // Turn off blue LED after transmission
  delay(200); // Keep blue LED on for 200ms
  digitalWrite(blueLedPin, LOW);

  Serial.println("------------------------");
}

// --- Ultrasonic Distance Measurement ---
float measureDistance() {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  long duration = pulseIn(echoPin, HIGH, 30000); // timeout 30ms (~5m range)
  float distance = duration * 0.0343 / 2; // Convert to cm
  if (distance <= 0 || distance > 400) distance = -1; // Invalid reading
  return distance;
}

// --- Threat Detection ---
bool checkThreats(float temp, float pressure, float airQuality, float co2, float distance, float soilMoisture) {
  bool threat = false;
  
  // Temperature threats
  if (temp < 5 || temp > 35) threat = true;
  
  // Pressure threats (storm/weather) - More realistic thresholds
  if (pressure < 980 || pressure > 1040) threat = true;
  
  // Air quality threats
  if (airQuality > 150) threat = true;
  
  // CO2 threats
  if (co2 > 1500) threat = true;
  
  // Flood detection (low distance = high water)
  if (distance > 0 && distance < 20) threat = true;
  
  // Drought detection
  if (soilMoisture < 15) threat = true;
  
  return threat;
}

// --- LED & Buzzer Control ---
void controlLEDs(bool threatDetected) {
  if (threatDetected) {
    // THREAT: Red LED + Buzzer
    digitalWrite(redLedPin, HIGH);
    digitalWrite(greenLedPin, LOW);
    
    // Buzzer alert pattern
    for(int i = 0; i < 3; i++) {
      digitalWrite(buzzerPin, HIGH);
      delay(100);
      digitalWrite(buzzerPin, LOW);
      delay(100);
    }
    
    Serial.println("🚨 THREAT DETECTED - Red LED & Buzzer Active");
  } else {
    // SAFE: Green LED
    digitalWrite(redLedPin, LOW);
    digitalWrite(greenLedPin, HIGH);
    digitalWrite(buzzerPin, LOW);
    
    Serial.println("✅ All Safe - Green LED Active");
  }
}

// --- LCD Display Update ---
void updateLCD(float temp, float pressure, float airQuality, float co2, bool motion, float distance) {
  lcd.clear();
  
  // Line 1: Temperature & Pressure
  lcd.setCursor(0, 0);
  lcd.printf("T:%.1fC P:%.0fhPa", temp, pressure);
  
  // Line 2: Air Quality & CO2
  lcd.setCursor(0, 1);
  lcd.printf("AQ:%.0f CO2:%.0f", airQuality, co2);
  
  // Line 3: Motion & Distance
  lcd.setCursor(0, 2);
  lcd.printf("Motion:%s Dist:%.0fcm", motion ? "YES" : "NO", distance);
  
  // Line 4: Status
  lcd.setCursor(0, 3);
  lcd.print("EcoLingua Active");
}