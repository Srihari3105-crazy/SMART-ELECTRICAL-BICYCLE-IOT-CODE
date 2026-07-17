/*
 * E-Cycle Monitor ESP8266 (NodeMCU)
 * ⚠️ WARNING: ESP8266 has limitations - ESP32 is STRONGLY RECOMMENDED
 * 
 * This is a modified version for ESP8266 with:
 * - Analog multiplexer support (CD4051)
 * - SoftwareSerial for GPS
 * - Reduced RAM usage
 * - 10-bit ADC resolution
 * 
 * Hardware Requirements:
 * - NodeMCU ESP8266
 * - CD4051 Analog Multiplexer (8-channel)
 * - ACS712 Current Sensor
 * - ZMPT101B Voltage Sensor
 * - GPS Module (NEO-6M)
 * - LCD 16x2 I2C
 * - 5V Relay Module
 */

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ArduinoJson.h>
#include <TinyGPS++.h>
#include <SoftwareSerial.h>
#include <ESP8266HTTPClient.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// WiFi Configuration
const char* ssid = "MECH_GF_1";
const char* password = "aruba357";

// Supabase Configuration
const char* SUPABASE_URL = "https://uaqibadvhndntfznnyxq.supabase.co";
const char* SUPABASE_ANON_KEY = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJpc3MiOiJzdXBhYmFzZSIsInJlZiI6InVhcWliYWR2aG5kbnRmem5ueXhxIiwicm9sZSI6ImFub24iLCJpYXQiOjE3NjQxMzMyMDEsImV4cCI6MjA3OTcwOTIwMX0.LB1JnKo5CcJLDA_YE8VKPy0Q1uPQwgnREq391Piqn2w";

String macAddress = "";

// LCD Display (16x2 I2C)
LiquidCrystal_I2C lcd(0x27, 16, 2);

// Web Server
ESP8266WebServer server(80);

// GPS Module - SoftwareSerial
TinyGPSPlus gps;
SoftwareSerial gpsSerial(D5, D6); // RX=D5, TX=D6
#define GPS_BAUD 9600

// Pin Definitions
const int ADC_PIN = A0;              // Single ADC pin
const int MUX_S0 = D1;               // Multiplexer select 0
const int MUX_S1 = D2;               // Multiplexer select 1
const int MUX_S2 = D3;               // Multiplexer select 2
const int LED_PIN = D4;              // Built-in LED (usually D4 on NodeMCU)
const int RELAY_PIN = D7;            // Relay control

// Multiplexer Channels
#define MUX_CURRENT_SENSOR   0
#define MUX_VOLTAGE_SENSOR   1

// Sensor Calibration
const float VOLTAGE_REF = 3.3;
const int ADC_RESOLUTION = 1023; // 10-bit ADC

// ACS712 Current Sensor
const float ACS_SENSITIVITY = 0.185;
const float ACS_ZERO_POINT = 1.65;

// ZMPT101B Voltage Sensor
const float VOLTAGE_CALIBRATION = 0.0405;

float sensorOffset = 0.0;

// Battery Configuration
const float BATTERY_VOLTAGE = 48.0;
const float BATTERY_CAPACITY = 20.0;

// Data Storage (reduced size for ESP8266)
struct SensorData {
  float current;
  float voltage;
  float power;
  float batteryPercent;
  float temperature;
  float latitude;
  float longitude;
  float speed;
  unsigned long timestamp;
};

SensorData sensorData;

// Statistics
float totalEnergyConsumed = 0.0;
float totalDistance = 0.0;
unsigned long lastUpdateTime = 0;
bool isCharging = false;
bool isRiding = false;

// Geofencing
struct GeoFence {
  bool enabled;
  float centerLat;
  float centerLon;
  float radius;
};
GeoFence geoFence = {false, 0.0, 0.0, 200.0};
bool isInFence = true;
bool relayEnabled = true;

// Rental System
struct RentalSession {
  bool isActive;
  String userId;
  String rfidUid;
  unsigned long startTime;
  float startDistance;
  float ratePerMinute;
};
RentalSession rental = {false, "", "", 0, 0.0, 2.0};
String cycleId = "CYCLE_001";

void setup() {
  Serial.begin(115200);
  delay(1000);
  
  pinMode(LED_PIN, OUTPUT);
  pinMode(RELAY_PIN, OUTPUT);
  pinMode(MUX_S0, OUTPUT);
  pinMode(MUX_S1, OUTPUT);
  pinMode(MUX_S2, OUTPUT);
  digitalWrite(RELAY_PIN, HIGH);
  
  // Get MAC address
  macAddress = WiFi.macAddress();
  
  Serial.println("\n\n=== E-Cycle Monitor (ESP8266) ===");
  Serial.println("==================================");
  Serial.print("ESP8266 MAC Address: ");
  Serial.println(macAddress);
  Serial.println("⚠️ ESP8266 has limitations!");
  Serial.println("   Consider upgrading to ESP32");
  Serial.println("==================================\n");
  
  // Initialize LCD
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("E-Cycle ESP8266");
  lcd.setCursor(0, 1);
  lcd.print("Initializing...");
  delay(2000);
  lcd.clear();
  
  Serial.println("Calibrating current sensor...");
  
  // Calibrate current sensor
  long sum = 0;
  for (int i = 0; i < 200; i++) { // Reduced samples
    sum += readMultiplexedChannel(MUX_CURRENT_SENSOR);
    delay(2);
  }
  sensorOffset = sum / 200.0;
  Serial.print("Current sensor offset: ");
  Serial.println(sensorOffset);
  
  // Initialize GPS
  gpsSerial.begin(GPS_BAUD);
  Serial.println("GPS Module initialized (SoftwareSerial)");
  
  // Initialize sensor data
  sensorData.voltage = BATTERY_VOLTAGE;
  sensorData.batteryPercent = 100.0;
  sensorData.temperature = 25.0;
  sensorData.latitude = 0.0;
  sensorData.longitude = 0.0;
  sensorData.speed = 0.0;
  
  // Connect to WiFi
  connectWiFi();
  
  // Update IP in Supabase
  if (WiFi.status() == WL_CONNECTED) {
    updateSupabaseIP();
  }
  
  // Setup web server
  setupServer();
  
  lastUpdateTime = millis();
  
  Serial.println("\nESP8266 Ready!");
  Serial.print("Free Heap: ");
  Serial.print(ESP.getFreeHeap());
  Serial.println(" bytes");
}

void loop() {
  server.handleClient();
  
  // Process GPS data (less frequent due to limited processing power)
  for (int i = 0; i < 10 && gpsSerial.available(); i++) {
    gps.encode(gpsSerial.read());
  }
  
  // Read sensors every 1000ms (slower than ESP32)
  if (millis() - lastUpdateTime >= 1000) {
    readSensors();
    updateStatistics();
    checkGeoFence();
    updateLCD();
    lastUpdateTime = millis();
  }
  
  // Update IP every 5 minutes
  static unsigned long lastSupabaseUpdate = 0;
  if (millis() - lastSupabaseUpdate >= 300000) {
    if (WiFi.status() == WL_CONNECTED) {
      updateSupabaseIP();
    }
    lastSupabaseUpdate = millis();
  }
  
  // Blink LED
  if (isRiding) {
    digitalWrite(LED_PIN, (millis() / 500) % 2);
  } else {
    digitalWrite(LED_PIN, LOW);
  }
  
  // Yield to prevent watchdog resets
  yield();
}

// Read from analog multiplexer channel
int readMultiplexedChannel(int channel) {
  // Set multiplexer channel (0-7)
  digitalWrite(MUX_S0, channel & 0x01);
  digitalWrite(MUX_S1, (channel >> 1) & 0x01);
  digitalWrite(MUX_S2, (channel >> 2) & 0x01);
  
  delayMicroseconds(100); // Let signal settle
  
  return analogRead(ADC_PIN);
}

void connectWiFi() {
  Serial.println("\n=== WiFi Configuration ===");
  Serial.print("SSID: ");
  Serial.println(ssid);
  Serial.println("Connecting...");
  
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 30) {
    delay(500);
    Serial.print(".");
    attempts++;
  }
  Serial.println();
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n✓ WiFi Connected!");
    Serial.print("IP: ");
    Serial.println(WiFi.localIP());
    Serial.print("Signal: ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");
  } else {
    Serial.println("\n✗ WiFi Failed!");
    WiFi.softAP("ECycle-ESP8266", "12345678");
    Serial.print("AP IP: ");
    Serial.println(WiFi.softAPIP());
  }
}

void setupServer() {
  server.on("/api/data", HTTP_GET, handleGetData);
  server.on("/api/stats", HTTP_GET, handleGetStats);
  server.on("/api/charging", HTTP_POST, handleChargingControl);
  server.on("/api/reset", HTTP_POST, handleReset);
  server.on("/api/health", HTTP_GET, handleHealth);
  server.on("/api/geofence", HTTP_POST, handleSetGeoFence);
  server.on("/api/geofence", HTTP_GET, handleGetGeoFence);
  server.on("/api/geofence", HTTP_DELETE, handleDeleteGeoFence);
  server.on("/api/relay", HTTP_POST, handleRelayControl);
  server.on("/api/display/ip", HTTP_GET, handleDisplayIP);
  server.on("/api/rental/status", HTTP_GET, handleGetRentalStatus);
  server.on("/api/rental/start", HTTP_POST, handleStartRental);
  server.on("/api/rental/end", HTTP_POST, handleEndRental);
  
  server.begin();
  Serial.println("HTTP server started");
}

void readSensors() {
  sensorData.current = readCurrent();
  sensorData.voltage = readVoltage();
  sensorData.power = sensorData.current * sensorData.voltage;
  
  if (sensorData.current < -0.5) {
    isCharging = true;
    isRiding = false;
  } else if (sensorData.current > 0.5) {
    isCharging = false;
    isRiding = true;
  } else {
    isCharging = false;
    isRiding = false;
  }
  
  readGPS(&sensorData.latitude, &sensorData.longitude, &sensorData.speed);
  sensorData.batteryPercent = estimateBatteryLevel();
  sensorData.timestamp = millis();
}

float readCurrent() {
  long total = 0;
  const int samples = 30; // Reduced for ESP8266
  
  for (int i = 0; i < samples; i++) {
    total += readMultiplexedChannel(MUX_CURRENT_SENSOR);
    yield(); // Prevent watchdog
  }
  
  float adcValue = total / (float)samples;
  float voltage = (adcValue / (float)ADC_RESOLUTION) * VOLTAGE_REF;
  float current = (voltage - ACS_ZERO_POINT) / ACS_SENSITIVITY;
  current = abs(current);
  
  if (current < 0.1) {
    current = 0.0;
  }
  
  return current;
}

float readVoltage() {
  long total = 0;
  const int samples = 30;
  
  for (int i = 0; i < samples; i++) {
    total += readMultiplexedChannel(MUX_VOLTAGE_SENSOR);
    yield();
  }
  
  float adcValue = total / (float)samples;
  float voltageOut = (adcValue / (float)ADC_RESOLUTION) * VOLTAGE_REF;
  float acVoltage = voltageOut / VOLTAGE_CALIBRATION;
  
  return acVoltage;
}

void readGPS(float* lat, float* lon, float* speed) {
  if (gps.location.isValid()) {
    *lat = gps.location.lat();
    *lon = gps.location.lng();
    
    if (gps.speed.isValid()) {
      *speed = gps.speed.kmph();
    } else {
      *speed = 0.0;
    }
  } else {
    *speed = 0.0;
  }
}

float estimateBatteryLevel() {
  float percent = 100.0 - (totalEnergyConsumed / (BATTERY_VOLTAGE * BATTERY_CAPACITY)) * 100.0;
  return constrain(percent, 0.0, 100.0);
}

void updateStatistics() {
  unsigned long currentTime = millis();
  float deltaTime = (currentTime - lastUpdateTime) / 1000.0 / 3600.0;
  
  if (isRiding && sensorData.current > 0) {
    totalEnergyConsumed += sensorData.power * deltaTime;
    totalDistance += sensorData.speed * deltaTime;
  }
}

float calculateDistance(float lat1, float lon1, float lat2, float lon2) {
  const float R = 6371000;
  float dLat = (lat2 - lat1) * PI / 180.0;
  float dLon = (lon2 - lon1) * PI / 180.0;
  
  float a = sin(dLat/2) * sin(dLat/2) +
            cos(lat1 * PI / 180.0) * cos(lat2 * PI / 180.0) *
            sin(dLon/2) * sin(dLon/2);
  float c = 2 * atan2(sqrt(a), sqrt(1-a));
  
  return R * c;
}

void checkGeoFence() {
  if (!geoFence.enabled) {
    isInFence = true;
    return;
  }
  
  if (sensorData.latitude == 0 && sensorData.longitude == 0) {
    return;
  }
  
  float distance = calculateDistance(
    sensorData.latitude, sensorData.longitude,
    geoFence.centerLat, geoFence.centerLon
  );
  
  bool wasInFence = isInFence;
  isInFence = distance <= geoFence.radius;
  
  if (wasInFence && !isInFence) {
    Serial.println("⚠️ GEOFENCE BREACH!");
    digitalWrite(RELAY_PIN, LOW);
    relayEnabled = false;
  }
  
  if (!wasInFence && isInFence && !relayEnabled) {
    Serial.println("✓ Back in geofence");
    digitalWrite(RELAY_PIN, HIGH);
    relayEnabled = true;
  }
}

void handleGetData() {
  // Use smaller JSON document for ESP8266
  DynamicJsonDocument doc(512);
  
  JsonObject voltage = doc.createNestedObject("voltage");
  voltage["alternatorVoltage"] = 0.0;
  voltage["solarVoltage"] = 0.0;
  voltage["batteryVoltage"] = round(sensorData.voltage * 10) / 10.0;
  voltage["current"] = round(sensorData.current * 100) / 100.0;
  voltage["power"] = round(sensorData.power * 10) / 10.0;
  voltage["timestamp"] = sensorData.timestamp;
  
  JsonObject gps_obj = doc.createNestedObject("gps");
  gps_obj["latitude"] = sensorData.latitude;
  gps_obj["longitude"] = sensorData.longitude;
  gps_obj["speed"] = round(sensorData.speed * 10) / 10.0;
  
  doc["batteryPercent"] = round(sensorData.batteryPercent * 10) / 10.0;
  doc["temperature"] = round(sensorData.temperature * 10) / 10.0;
  doc["isCharging"] = isCharging;
  doc["isRiding"] = isRiding;
  doc["relay"] = relayEnabled;
  doc["buzzer"] = false;
  doc["isInFence"] = isInFence;
  doc["geoFenceEnabled"] = geoFence.enabled;
  doc["timestamp"] = sensorData.timestamp;
  doc["macAddress"] = macAddress;
  doc["ipAddress"] = WiFi.localIP().toString();
  doc["rentalActive"] = rental.isActive;
  doc["cycleId"] = cycleId;
  
  String response;
  serializeJson(doc, response);
  
  server.send(200, "application/json", response);
}

void handleGetStats() {
  DynamicJsonDocument doc(256);
  
  doc["totalEnergy"] = round(totalEnergyConsumed * 10) / 10.0;
  doc["totalDistance"] = round(totalDistance * 10) / 10.0;
  doc["efficiency"] = totalDistance > 0 ? round((totalDistance / (totalEnergyConsumed / 1000.0)) * 10) / 10.0 : 0;
  doc["uptime"] = millis() / 1000;
  
  String response;
  serializeJson(doc, response);
  
  server.send(200, "application/json", response);
}

void handleChargingControl() {
  server.send(200, "application/json", "{\"status\":\"ok\"}");
}

void handleReset() {
  totalEnergyConsumed = 0.0;
  totalDistance = 0.0;
  server.send(200, "application/json", "{\"status\":\"reset\"}");
}

void handleHealth() {
  DynamicJsonDocument doc(128);
  doc["status"] = "ok";
  doc["uptime"] = millis() / 1000;
  doc["freeHeap"] = ESP.getFreeHeap();
  doc["wifiRSSI"] = WiFi.RSSI();
  
  String response;
  serializeJson(doc, response);
  
  server.send(200, "application/json", response);
}

void handleSetGeoFence() {
  if (server.hasArg("plain")) {
    String body = server.arg("plain");
    DynamicJsonDocument doc(256);
    deserializeJson(doc, body);
    
    geoFence.enabled = doc["enabled"] | true;
    geoFence.centerLat = doc["latitude"];
    geoFence.centerLon = doc["longitude"];
    geoFence.radius = doc["radius"] | 200.0;
    
    server.send(200, "application/json", "{\"status\":\"ok\"}");
  } else {
    server.send(400, "application/json", "{\"error\":\"No data\"}");
  }
}

void handleGetGeoFence() {
  DynamicJsonDocument doc(256);
  doc["enabled"] = geoFence.enabled;
  doc["latitude"] = geoFence.centerLat;
  doc["longitude"] = geoFence.centerLon;
  doc["radius"] = geoFence.radius;
  doc["isInFence"] = isInFence;
  
  String response;
  serializeJson(doc, response);
  server.send(200, "application/json", response);
}

void handleDeleteGeoFence() {
  geoFence.enabled = false;
  isInFence = true;
  
  if (!relayEnabled) {
    digitalWrite(RELAY_PIN, HIGH);
    relayEnabled = true;
  }
  
  server.send(200, "application/json", "{\"status\":\"deleted\"}");
}

void handleRelayControl() {
  if (server.hasArg("plain")) {
    String body = server.arg("plain");
    DynamicJsonDocument doc(128);
    deserializeJson(doc, body);
    
    bool enable = doc["enable"];
    digitalWrite(RELAY_PIN, enable ? HIGH : LOW);
    relayEnabled = enable;
    
    server.send(200, "application/json", "{\"status\":\"ok\"}");
  } else {
    server.send(400, "application/json", "{\"error\":\"No data\"}");
  }
}

void handleDisplayIP() {
  String ipAddress = WiFi.localIP().toString();
  
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("IP Address:");
  lcd.setCursor(0, 1);
  lcd.print(ipAddress);
  
  DynamicJsonDocument doc(128);
  doc["status"] = "ok";
  doc["ip"] = ipAddress;
  doc["mac"] = macAddress;
  
  String response;
  serializeJson(doc, response);
  server.send(200, "application/json", response);
  
  delay(5000);
  lcd.clear();
}

void handleGetRentalStatus() {
  DynamicJsonDocument doc(512);
  
  doc["cycleId"] = cycleId;
  doc["isActive"] = rental.isActive;
  doc["available"] = !rental.isActive;
  
  if (rental.isActive) {
    doc["userId"] = rental.userId;
    doc["rfidUid"] = rental.rfidUid;
    doc["startTime"] = rental.startTime;
    
    unsigned long duration = (millis() - rental.startTime) / 1000;
    float durationMinutes = duration / 60.0;
    float cost = durationMinutes * rental.ratePerMinute;
    float distance = totalDistance - rental.startDistance;
    
    doc["durationSeconds"] = duration;
    doc["currentCost"] = round(cost * 100) / 100.0;
    doc["distanceTraveled"] = round(distance * 100) / 100.0;
    doc["ratePerMinute"] = rental.ratePerMinute;
  }
  
  doc["batteryPercent"] = round(sensorData.batteryPercent * 10) / 10.0;
  doc["latitude"] = sensorData.latitude;
  doc["longitude"] = sensorData.longitude;
  doc["speed"] = round(sensorData.speed * 10) / 10.0;
  
  String response;
  serializeJson(doc, response);
  server.send(200, "application/json", response);
}

void handleStartRental() {
  if (server.hasArg("plain")) {
    String body = server.arg("plain");
    DynamicJsonDocument doc(256);
    deserializeJson(doc, body);
    
    if (rental.isActive) {
      server.send(409, "application/json", "{\"error\":\"Already rented\"}");
      return;
    }
    
    rental.isActive = true;
    rental.userId = doc["userId"].as<String>();
    rental.rfidUid = doc["rfidUid"] | "";
    rental.startTime = millis();
    rental.startDistance = totalDistance;
    rental.ratePerMinute = doc["ratePerMinute"] | 2.0;
    
    digitalWrite(RELAY_PIN, HIGH);
    relayEnabled = true;
    
    DynamicJsonDocument response(256);
    response["status"] = "started";
    response["cycleId"] = cycleId;
    response["startTime"] = rental.startTime;
    response["ratePerMinute"] = rental.ratePerMinute;
    
    String responseStr;
    serializeJson(response, responseStr);
    server.send(200, "application/json", responseStr);
  } else {
    server.send(400, "application/json", "{\"error\":\"No data\"}");
  }
}

void handleEndRental() {
  if (!rental.isActive) {
    server.send(404, "application/json", "{\"error\":\"No active rental\"}");
    return;
  }
  
  unsigned long endTime = millis();
  unsigned long duration = (endTime - rental.startTime) / 1000;
  float durationMinutes = duration / 60.0;
  float finalCost = durationMinutes * rental.ratePerMinute;
  float distance = totalDistance - rental.startDistance;
  
  DynamicJsonDocument response(512);
  response["status"] = "ended";
  response["cycleId"] = cycleId;
  response["userId"] = rental.userId;
  response["startTime"] = rental.startTime;
  response["endTime"] = endTime;
  response["durationSeconds"] = duration;
  response["finalCost"] = round(finalCost * 100) / 100.0;
  response["distanceTraveled"] = round(distance * 100) / 100.0;
  response["averageSpeed"] = durationMinutes > 0 ? round((distance / (durationMinutes / 60.0)) * 10) / 10.0 : 0;
  response["endLocation"]["lat"] = sensorData.latitude;
  response["endLocation"]["lon"] = sensorData.longitude;
  
  digitalWrite(RELAY_PIN, LOW);
  relayEnabled = false;
  
  rental.isActive = false;
  rental.userId = "";
  rental.rfidUid = "";
  rental.startTime = 0;
  rental.startDistance = 0.0;
  
  String responseStr;
  serializeJson(response, responseStr);
  server.send(200, "application/json", responseStr);
}

void updateSupabaseIP() {
  WiFiClient client;
  HTTPClient http;
  
  String currentIP = WiFi.localIP().toString();
  String url = String(SUPABASE_URL) + "/rest/v1/cycles?mac_address=eq." + macAddress;
  
  DynamicJsonDocument doc(256);
  doc["current_ip"] = currentIP;
  doc["last_seen"] = "now()";
  
  String jsonPayload;
  serializeJson(doc, jsonPayload);
  
  http.begin(client, url);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("apikey", SUPABASE_ANON_KEY);
  http.addHeader("Authorization", String("Bearer ") + SUPABASE_ANON_KEY);
  http.addHeader("Prefer", "return=minimal");
  
  int httpCode = http.PATCH(jsonPayload);
  
  if (httpCode == 200 || httpCode == 204) {
    Serial.println("✓ IP updated in Supabase");
  } else {
    Serial.print("✗ Failed: ");
    Serial.println(httpCode);
  }
  
  http.end();
}

void updateLCD() {
  static unsigned long lastDebug = 0;
  if (millis() - lastDebug >= 5000) {
    Serial.println("\n=== Sensor Readings ===");
    Serial.print("Voltage: ");
    Serial.print(sensorData.voltage, 2);
    Serial.println(" V");
    Serial.print("Current: ");
    Serial.print(sensorData.current, 2);
    Serial.println(" A");
    Serial.print("Power: ");
    Serial.print(sensorData.power, 2);
    Serial.println(" W");
    Serial.print("GPS: ");
    Serial.println(gps.location.isValid() ? "YES" : "NO");
    Serial.print("Free Heap: ");
    Serial.print(ESP.getFreeHeap());
    Serial.println(" bytes");
    Serial.println("======================\n");
    lastDebug = millis();
  }
  
  char line1[17];
  snprintf(line1, sizeof(line1), "V:%-4.1fV I:%-4.2fA", sensorData.voltage, sensorData.current);
  lcd.setCursor(0, 0);
  lcd.print(line1);
  
  lcd.setCursor(0, 1);
  if (gps.location.isValid()) {
    char line2[17];
    snprintf(line2, sizeof(line2), "%-6.2f,%-7.2f", sensorData.latitude, sensorData.longitude);
    lcd.print(line2);
  } else {
    if (isCharging) {
      lcd.print("CHARGING        ");
    } else if (isRiding) {
      char line2[17];
      snprintf(line2, sizeof(line2), "RIDING %-3.0fkm/h  ", sensorData.speed);
      lcd.print(line2);
    } else {
      lcd.print("No GPS Fix      ");
    }
  }
}
