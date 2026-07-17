/*
 * E-Cycle Monitor ESP32
 * Sensors: ACS712 (Current), ZMPT101B (Voltage), GPS, LCD Display
 */

#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <TinyGPS++.h>
#include <HardwareSerial.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// WiFi Configuration
const char* ssid = "MECH_GF_1";
const char* password = "aruba357";

// Supabase Configuration
const char* SUPABASE_URL = "https://uaqibadvhndntfznnyxq.supabase.co";
const char* SUPABASE_ANON_KEY = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJpc3MiOiJzdXBhYmFzZSIsInJlZiI6InVhcWliYWR2aG5kbnRmem5ueXhxIiwicm9sZSI6ImFub24iLCJpYXQiOjE3NjQxMzMyMDEsImV4cCI6MjA3OTcwOTIwMX0.LB1JnKo5CcJLDA_YE8VKPy0Q1uPQwgnREq391Piqn2w";

String macAddress = ""; // ESP32 MAC address

// LCD Display (16x2 I2C)
LiquidCrystal_I2C lcd(0x27, 16, 2);

// Web Server
WebServer server(80);

// GPS Module
TinyGPSPlus gps;
HardwareSerial gpsSerial(2);
#define RXD2 16
#define TXD2 17
#define GPS_BAUD 9600

// Pin Definitions
const int VOLTAGE_SENSOR_PIN = 34;  // ZMPT101B voltage sensor (GPIO34)
const int CURRENT_SENSOR_PIN = 35;  // ACS712 current sensor (GPIO35)
const int LED_PIN = 2;              // Built-in LED
const int RELAY_PIN = 5;            // Relay control pin (for motor disable)

// Sensor Calibration
const float VOLTAGE_REF = 3.3;           // ESP32 ADC reference voltage
const int ADC_RESOLUTION = 4095;         // 12-bit ADC (0-4095)

// ACS712 Current Sensor
const float ACS_SENSITIVITY = 0.185;     // 5A=0.185, 20A=0.100, 30A=0.066
const float ACS_ZERO_POINT = 1.65;       // Zero current voltage (Vcc/2)

// ZMPT101B Voltage Sensor  
const float VOLTAGE_CALIBRATION = 0.0405; // Calibration factor for AC voltage

float sensorOffset = 0.0;                // Current sensor offset (calibrated in setup)

// Battery Configuration
const float BATTERY_VOLTAGE = 48.0;  // Nominal battery voltage
const float BATTERY_CAPACITY = 20.0; // Battery capacity in Ah

// Data Storage
struct SensorData {
  float current;           // Current in Amps
  float voltage;           // Voltage in Volts (placeholder)
  float power;             // Power in Watts
  float batteryPercent;    // Battery percentage (estimated)
  float temperature;       // Temperature in Celsius (placeholder)
  float latitude;          // GPS latitude (placeholder)
  float longitude;         // GPS longitude (placeholder)
  float speed;             // Speed in km/h (placeholder)
  unsigned long timestamp; // Timestamp
};

SensorData sensorData;

// Statistics
float totalEnergyConsumed = 0.0;  // Wh
float totalDistance = 0.0;        // km
unsigned long lastUpdateTime = 0;
bool isCharging = false;
bool isRiding = false;

// Geofencing
struct GeoFence {
  bool enabled;
  float centerLat;
  float centerLon;
  float radius; // in meters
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
  float ratePerMinute; // Cost per minute
};
RentalSession rental = {false, "", "", 0, 0.0, 2.0}; // Default: $2/min
String cycleId = "CYCLE_001"; // Unique cycle identifier

void setup() {
  Serial.begin(115200);
  delay(1000); // Wait for serial monitor to initialize
  
  pinMode(LED_PIN, OUTPUT);
  pinMode(CURRENT_SENSOR_PIN, INPUT);
  pinMode(VOLTAGE_SENSOR_PIN, INPUT);
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, HIGH); // Motor enabled by default
  
  // Set ADC resolution to 12-bit
  analogReadResolution(12);
  
  // Get MAC address
  macAddress = WiFi.macAddress();
  
  Serial.println("\n\n=== E-Cycle Monitor Starting ===");
  Serial.println("================================");
  Serial.print("ESP32 MAC Address: ");
  Serial.println(macAddress);
  Serial.println("** Place this MAC on device sticker **");
  Serial.println("================================\n");
  
  // Initialize LCD
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("E-Cycle Monitor");
  lcd.setCursor(0, 1);
  lcd.print("Initializing...");
  delay(2000);
  lcd.clear();
  
  Serial.println("Calibrating current sensor offset...");
  
  // Calibrate current sensor offset (sensor midpoint) — average of 500 samples
  long sum = 0;
  for (int i = 0; i < 500; i++) {
    sum += analogRead(CURRENT_SENSOR_PIN);
    delay(1);
  }
  sensorOffset = sum / 500.0;
  Serial.print("Current sensor offset: ");
  Serial.println(sensorOffset);
  
  // Initialize GPS
  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, RXD2, TXD2);
  Serial.println("GPS Module initialized");
  Serial.println("Waiting for satellite fix...");
  
  // Initialize sensor data
  sensorData.voltage = BATTERY_VOLTAGE;
  sensorData.batteryPercent = 100.0;
  sensorData.temperature = 25.0;
  sensorData.latitude = 0.0;
  sensorData.longitude = 0.0;
  sensorData.speed = 0.0;
  
  // Connect to WiFi
  connectWiFi();
  
  // Update IP address in Supabase
  if (WiFi.status() == WL_CONNECTED) {
    updateSupabaseIP();
  }
  
  // Setup web server routes
  setupServer();
  
  lastUpdateTime = millis();
}

void loop() {
  server.handleClient();
  
  // Process GPS data
  while (gpsSerial.available() > 0) {
    gps.encode(gpsSerial.read());
  }
  
  // Read sensors every 500ms to reduce load and allow faster API responses
  if (millis() - lastUpdateTime >= 500) {
    readSensors();
    updateStatistics();
    checkGeoFence();
    updateLCD();
    lastUpdateTime = millis();
  }
  
  // Update IP in Supabase every 5 minutes
  static unsigned long lastSupabaseUpdate = 0;
  if (millis() - lastSupabaseUpdate >= 300000) { // 5 minutes
    if (WiFi.status() == WL_CONNECTED) {
      updateSupabaseIP();
    }
    lastSupabaseUpdate = millis();
  }
  
  // Blink LED when riding
  if (isRiding) {
    digitalWrite(LED_PIN, (millis() / 500) % 2);
  } else {
    digitalWrite(LED_PIN, LOW);
  }
}

void connectWiFi() {
  Serial.println("\n=== WiFi Configuration ===");
  Serial.print("SSID: ");
  Serial.println(ssid);
  Serial.println("Connecting to WiFi...");
  
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 30) {
    delay(500);
    Serial.print(".");
    attempts++;
    
    if (attempts % 10 == 0) {
      Serial.print(" (");
      Serial.print(attempts);
      Serial.print("/30)");
    }
  }
  Serial.println();
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n✓ WiFi Connected Successfully!");
    Serial.println("================================");
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());
    Serial.print("Signal Strength (RSSI): ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");
    Serial.println("================================");
    Serial.println("Use this IP in your React Native app:");
    Serial.print("  esp32Service.setESP32IP('");
    Serial.print(WiFi.localIP());
    Serial.println("');");
    Serial.println("================================\n");
  } else {
    Serial.println("\n✗ WiFi Connection Failed!");
    Serial.println("Reason: ");
    switch (WiFi.status()) {
      case WL_NO_SSID_AVAIL:
        Serial.println("  - SSID not found. Check WiFi name.");
        break;
      case WL_CONNECT_FAILED:
        Serial.println("  - Connection failed. Check password.");
        break;
      case WL_IDLE_STATUS:
        Serial.println("  - WiFi is idle.");
        break;
      default:
        Serial.print("  - Status code: ");
        Serial.println(WiFi.status());
        break;
    }
    Serial.println("\nStarting in AP mode...");
    WiFi.softAP("ECycle-ESP32", "12345678");
    Serial.println("================================");
    Serial.println("AP Mode Active");
    Serial.print("AP IP Address: ");
    Serial.println(WiFi.softAPIP());
    Serial.println("AP SSID: ECycle-ESP32");
    Serial.println("AP Password: 12345678");
    Serial.println("================================\n");
  }
}

void setupServer() {
  // CORS headers for all routes
  server.enableCORS(true);
  
  // Main sensor data endpoint
  server.on("/api/data", HTTP_GET, handleGetData);
  
  // Statistics endpoint
  server.on("/api/stats", HTTP_GET, handleGetStats);
  
  // Charging control endpoint
  server.on("/api/charging", HTTP_POST, handleChargingControl);
  
  // Reset statistics
  server.on("/api/reset", HTTP_POST, handleReset);
  
  // Health check
  server.on("/api/health", HTTP_GET, handleHealth);
  
  // Geofencing endpoints
  server.on("/api/geofence", HTTP_POST, handleSetGeoFence);
  server.on("/api/geofence", HTTP_GET, handleGetGeoFence);
  server.on("/api/geofence", HTTP_DELETE, handleDeleteGeoFence);
  
  // Relay control
  server.on("/api/relay", HTTP_POST, handleRelayControl);
  
  // Display IP on LCD
  server.on("/api/display/ip", HTTP_GET, handleDisplayIP);
  
  // Rental endpoints
  server.on("/api/rental/status", HTTP_GET, handleGetRentalStatus);
  server.on("/api/rental/start", HTTP_POST, handleStartRental);
  server.on("/api/rental/end", HTTP_POST, handleEndRental);
  server.on("/api/rfid/scan", HTTP_GET, handleRFIDScan);
  
  server.begin();
  Serial.println("HTTP server started");
}

void readSensors() {
  // Read current sensor
  sensorData.current = readCurrent();
  
  // Read voltage sensor (ZMPT101B)
  sensorData.voltage = readVoltage();
  
  // Calculate power
  sensorData.power = sensorData.current * sensorData.voltage;
  sensorData.power = sensorData.current * sensorData.voltage;
  
  // Determine if charging or riding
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
  
  // TODO: Read temperature sensor when available
  // sensorData.temperature = readTemperature();
  
  // Read GPS data
  readGPS(&sensorData.latitude, &sensorData.longitude, &sensorData.speed);
  
  // Estimate battery percentage based on voltage
  sensorData.batteryPercent = estimateBatteryLevel();
  
  sensorData.timestamp = millis();
}

float readCurrent() {
  // Read multiple samples for accuracy
  long total = 0;
  const int samples = 50;
  
  for (int i = 0; i < samples; i++) {
    total += analogRead(CURRENT_SENSOR_PIN);
  }
  
  float adcValue = total / (float)samples;
  
  // Convert ADC value to voltage
  float voltage = (adcValue / (float)ADC_RESOLUTION) * VOLTAGE_REF;
  
  // Calculate current using ACS712 formula
  float current = (voltage - ACS_ZERO_POINT) / ACS_SENSITIVITY;
  current = abs(current); // Absolute value
  
  // Apply dead zone to filter noise
  if (current < 0.1) {
    current = 0.0;
  }
  
  return current;
}

float readVoltage() {
  // Read multiple samples for AC voltage
  long total = 0;
  const int samples = 50;
  
  for (int i = 0; i < samples; i++) {
    total += analogRead(VOLTAGE_SENSOR_PIN);
  }
  
  float adcValue = total / (float)samples;
  
  // Convert ADC value to voltage
  float voltageOut = (adcValue / (float)ADC_RESOLUTION) * VOLTAGE_REF;
  
  // Calculate AC voltage using ZMPT101B calibration
  float acVoltage = voltageOut / VOLTAGE_CALIBRATION;
  
  return acVoltage;
}

// Placeholder function for temperature sensor
float readTemperature() {
  // TODO: Implement when temperature sensor is connected
  // Example: DS18B20, DHT22, or BMP280
  // return sensor.readTemperature();
  
  return 25.0 + random(-5, 5); // Simulated temperature
}

// Read GPS data from module
void readGPS(float* lat, float* lon, float* speed) {
  if (gps.location.isValid()) {
    *lat = gps.location.lat();
    *lon = gps.location.lng();
    
    // Get speed in km/h
    if (gps.speed.isValid()) {
      *speed = gps.speed.kmph();
    } else {
      *speed = 0.0;
    }
  } else {
    // Keep last known position if GPS signal is lost
    // lat and lon retain their previous values
    *speed = 0.0;
  }
}

float estimateBatteryLevel() {
  // Simple estimation based on voltage (placeholder)
  // TODO: Implement proper battery monitoring when voltage sensor is available
  float percent = 100.0 - (totalEnergyConsumed / (BATTERY_VOLTAGE * BATTERY_CAPACITY)) * 100.0;
  return constrain(percent, 0.0, 100.0);
}

void updateStatistics() {
  unsigned long currentTime = millis();
  float deltaTime = (currentTime - lastUpdateTime) / 1000.0 / 3600.0; // hours
  
  if (isRiding && sensorData.current > 0) {
    // Accumulate energy consumption
    totalEnergyConsumed += sensorData.power * deltaTime; // Wh
    
    // Accumulate distance (if speed is available)
    totalDistance += sensorData.speed * deltaTime; // km
  }
}

// Calculate distance between two GPS coordinates (Haversine formula)
float calculateDistance(float lat1, float lon1, float lat2, float lon2) {
  const float R = 6371000; // Earth radius in meters
  float dLat = (lat2 - lat1) * PI / 180.0;
  float dLon = (lon2 - lon1) * PI / 180.0;
  
  float a = sin(dLat/2) * sin(dLat/2) +
            cos(lat1 * PI / 180.0) * cos(lat2 * PI / 180.0) *
            sin(dLon/2) * sin(dLon/2);
  float c = 2 * atan2(sqrt(a), sqrt(1-a));
  
  return R * c; // Distance in meters
}

// Check if vehicle is within geofence
void checkGeoFence() {
  if (!geoFence.enabled) {
    isInFence = true;
    return;
  }
  
  // Only check if we have valid GPS coordinates
  if (sensorData.latitude == 0 && sensorData.longitude == 0) {
    return; // No GPS fix yet
  }
  
  float distance = calculateDistance(
    sensorData.latitude, sensorData.longitude,
    geoFence.centerLat, geoFence.centerLon
  );
  
  bool wasInFence = isInFence;
  isInFence = distance <= geoFence.radius;
  
  // If vehicle just left the fence, disable relay (motor)
  if (wasInFence && !isInFence) {
    Serial.println("⚠️ GEOFENCE BREACH! Disabling motor...");
    digitalWrite(RELAY_PIN, LOW);
    relayEnabled = false;
  }
  
  // If back in fence, re-enable relay
  if (!wasInFence && isInFence && !relayEnabled) {
    Serial.println("✓ Back in geofence. Re-enabling motor.");
    digitalWrite(RELAY_PIN, HIGH);
    relayEnabled = true;
  }
}

void handleGetData() {
  StaticJsonDocument<512> doc;
  
  // Create nested voltage object
  JsonObject voltage = doc.createNestedObject("voltage");
  voltage["alternatorVoltage"] = 0.0; // Not available yet
  voltage["solarVoltage"] = 0.0; // Not available yet
  voltage["batteryVoltage"] = round(sensorData.voltage * 10) / 10.0;
  voltage["current"] = round(sensorData.current * 100) / 100.0;
  voltage["power"] = round(sensorData.power * 10) / 10.0;
  voltage["timestamp"] = sensorData.timestamp;
  
  // Create nested gps object
  JsonObject gps_obj = doc.createNestedObject("gps");
  gps_obj["latitude"] = sensorData.latitude;
  gps_obj["longitude"] = sensorData.longitude;
  gps_obj["speed"] = round(sensorData.speed * 10) / 10.0;
  
  // Additional fields
  doc["batteryPercent"] = round(sensorData.batteryPercent * 10) / 10.0;
  doc["temperature"] = round(sensorData.temperature * 10) / 10.0;
  doc["isCharging"] = isCharging;
  doc["isRiding"] = isRiding;
  doc["relay"] = relayEnabled;
  doc["buzzer"] = false; // Placeholder
  doc["isInFence"] = isInFence;
  doc["geoFenceEnabled"] = geoFence.enabled;
  doc["timestamp"] = sensorData.timestamp;
  
  // Device identification (for security verification)
  doc["macAddress"] = macAddress;
  doc["ipAddress"] = WiFi.localIP().toString();
  
  // Rental info
  doc["rentalActive"] = rental.isActive;
  doc["cycleId"] = cycleId;
  
  String response;
  serializeJson(doc, response);
  
  server.send(200, "application/json", response);
}

void handleGetStats() {
  StaticJsonDocument<256> doc;
  
  doc["totalEnergy"] = round(totalEnergyConsumed * 10) / 10.0;
  doc["totalDistance"] = round(totalDistance * 10) / 10.0;
  doc["efficiency"] = totalDistance > 0 ? round((totalDistance / (totalEnergyConsumed / 1000.0)) * 10) / 10.0 : 0;
  doc["uptime"] = millis() / 1000;
  
  String response;
  serializeJson(doc, response);
  
  server.send(200, "application/json", response);
}

void handleChargingControl() {
  if (server.hasArg("plain")) {
    String body = server.arg("plain");
    StaticJsonDocument<128> doc;
    deserializeJson(doc, body);
    
    // TODO: Implement charging control relay when available
    // bool enable = doc["enable"];
    // digitalWrite(CHARGING_RELAY_PIN, enable ? HIGH : LOW);
    
    server.send(200, "application/json", "{\"status\":\"ok\"}");
  } else {
    server.send(400, "application/json", "{\"error\":\"No data\"}");
  }
}

void handleReset() {
  totalEnergyConsumed = 0.0;
  totalDistance = 0.0;
  server.send(200, "application/json", "{\"status\":\"reset\"}");
}

void handleHealth() {
  StaticJsonDocument<128> doc;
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
    StaticJsonDocument<256> doc;
    deserializeJson(doc, body);
    
    geoFence.enabled = doc["enabled"] | true;
    geoFence.centerLat = doc["latitude"];
    geoFence.centerLon = doc["longitude"];
    geoFence.radius = doc["radius"] | 200.0;
    
    Serial.println("Geofence set:");
    Serial.print("  Center: ");
    Serial.print(geoFence.centerLat, 6);
    Serial.print(", ");
    Serial.println(geoFence.centerLon, 6);
    Serial.print("  Radius: ");
    Serial.print(geoFence.radius);
    Serial.println("m");
    
    server.send(200, "application/json", "{\"status\":\"ok\"}");
  } else {
    server.send(400, "application/json", "{\"error\":\"No data\"}");
  }
}

void handleGetGeoFence() {
  StaticJsonDocument<256> doc;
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
  geoFence.centerLat = 0.0;
  geoFence.centerLon = 0.0;
  isInFence = true;
  
  // Re-enable relay when geofence is disabled
  if (!relayEnabled) {
    digitalWrite(RELAY_PIN, HIGH);
    relayEnabled = true;
  }
  
  Serial.println("Geofence disabled");
  server.send(200, "application/json", "{\"status\":\"deleted\"}");
}

void handleRelayControl() {
  if (server.hasArg("plain")) {
    String body = server.arg("plain");
    StaticJsonDocument<128> doc;
    deserializeJson(doc, body);
    
    bool enable = doc["enable"];
    digitalWrite(RELAY_PIN, enable ? HIGH : LOW);
    relayEnabled = enable;
    
    Serial.print("Relay (Motor) ");
    Serial.println(enable ? "ENABLED" : "DISABLED");
    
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
  
  Serial.println("=== IP Address Display ===");
  Serial.print("IP: ");
  Serial.println(ipAddress);
  Serial.print("MAC: ");
  Serial.println(macAddress);
  Serial.println("==========================");
  
  StaticJsonDocument<128> doc;
  doc["status"] = "ok";
  doc["ip"] = ipAddress;
  doc["mac"] = macAddress;
  
  String response;
  serializeJson(doc, response);
  server.send(200, "application/json", response);
  
  // Resume normal display after 5 seconds
  delay(5000);
  lcd.clear();
}

// ===== RENTAL SYSTEM ENDPOINTS =====

void handleGetRentalStatus() {
  StaticJsonDocument<512> doc;
  
  doc["cycleId"] = cycleId;
  doc["isActive"] = rental.isActive;
  doc["available"] = !rental.isActive;
  
  if (rental.isActive) {
    doc["userId"] = rental.userId;
    doc["rfidUid"] = rental.rfidUid;
    doc["startTime"] = rental.startTime;
    
    // Calculate duration and cost
    unsigned long duration = (millis() - rental.startTime) / 1000; // seconds
    float durationMinutes = duration / 60.0;
    float cost = durationMinutes * rental.ratePerMinute;
    float distance = totalDistance - rental.startDistance;
    
    doc["durationSeconds"] = duration;
    doc["currentCost"] = round(cost * 100) / 100.0;
    doc["distanceTraveled"] = round(distance * 100) / 100.0;
    doc["ratePerMinute"] = rental.ratePerMinute;
  }
  
  // Cycle status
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
    StaticJsonDocument<256> doc;
    deserializeJson(doc, body);
    
    if (rental.isActive) {
      server.send(409, "application/json", "{\"error\":\"Cycle already rented\"}");
      return;
    }
    
    // Start rental session
    rental.isActive = true;
    rental.userId = doc["userId"].as<String>();
    rental.rfidUid = doc["rfidUid"] | "";
    rental.startTime = millis();
    rental.startDistance = totalDistance;
    rental.ratePerMinute = doc["ratePerMinute"] | 2.0;
    
    // Enable motor
    digitalWrite(RELAY_PIN, HIGH);
    relayEnabled = true;
    
    Serial.println("=== RENTAL STARTED ===");
    Serial.print("User ID: ");
    Serial.println(rental.userId);
    Serial.print("RFID: ");
    Serial.println(rental.rfidUid);
    Serial.println("======================");
    
    StaticJsonDocument<256> response;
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
  
  // Calculate final stats
  unsigned long endTime = millis();
  unsigned long duration = (endTime - rental.startTime) / 1000;
  float durationMinutes = duration / 60.0;
  float finalCost = durationMinutes * rental.ratePerMinute;
  float distance = totalDistance - rental.startDistance;
  
  Serial.println("=== RENTAL ENDED ===");
  Serial.print("Duration: ");
  Serial.print(durationMinutes);
  Serial.println(" minutes");
  Serial.print("Cost: $");
  Serial.println(finalCost);
  Serial.print("Distance: ");
  Serial.print(distance);
  Serial.println(" km");
  Serial.println("====================");
  
  // Prepare response
  StaticJsonDocument<512> response;
  response["status"] = "ended";
  response["cycleId"] = cycleId;
  response["userId"] = rental.userId;
  response["startTime"] = rental.startTime;
  response["endTime"] = endTime;
  response["durationSeconds"] = duration;
  response["finalCost"] = round(finalCost * 100) / 100.0;
  response["distanceTraveled"] = round(distance * 100) / 100.0;
  response["averageSpeed"] = durationMinutes > 0 ? round((distance / (durationMinutes / 60.0)) * 10) / 10.0 : 0;
  response["startLocation"]["lat"] = rental.startDistance; // Placeholder
  response["startLocation"]["lon"] = 0;
  response["endLocation"]["lat"] = sensorData.latitude;
  response["endLocation"]["lon"] = sensorData.longitude;
  
  // Disable motor
  digitalWrite(RELAY_PIN, LOW);
  relayEnabled = false;
  
  // Clear rental session
  rental.isActive = false;
  rental.userId = "";
  rental.rfidUid = "";
  rental.startTime = 0;
  rental.startDistance = 0.0;
  
  String responseStr;
  serializeJson(response, responseStr);
  server.send(200, "application/json", responseStr);
}

void handleRFIDScan() {
  // Placeholder for RFID scanning
  // In real implementation, this would read from RC522 module
  StaticJsonDocument<256> doc;
  
  // Simulate RFID card detection (replace with actual RFID reader code)
  doc["detected"] = false;
  doc["uid"] = "";
  doc["message"] = "RFID module not connected. Add RC522 hardware.";
  
  // When you add RC522 hardware, return:
  // doc["detected"] = true;
  // doc["uid"] = "A1:B2:C3:D4";
  // doc["cardType"] = "MIFARE 1KB";
  
  String response;
  serializeJson(doc, response);
  server.send(200, "application/json", response);
}

// Update current IP address in Supabase
void updateSupabaseIP() {
  HTTPClient http;
  
  String currentIP = WiFi.localIP().toString();
  String url = String(SUPABASE_URL) + "/rest/v1/cycles?mac_address=eq." + macAddress;
  
  // Create JSON payload
  StaticJsonDocument<256> doc;
  doc["current_ip"] = currentIP;
  doc["last_seen"] = "now()";
  
  String jsonPayload;
  serializeJson(doc, jsonPayload);
  
  http.begin(url);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("apikey", SUPABASE_ANON_KEY);
  http.addHeader("Authorization", String("Bearer ") + SUPABASE_ANON_KEY);
  http.addHeader("Prefer", "return=minimal");
  
  int httpCode = http.PATCH(jsonPayload);
  
  if (httpCode == 200 || httpCode == 204) {
    Serial.println("✓ IP updated in Supabase");
    Serial.print("  MAC: ");
    Serial.println(macAddress);
    Serial.print("  IP: ");
    Serial.println(currentIP);
  } else {
    Serial.print("✗ Failed to update IP in Supabase. HTTP Code: ");
    Serial.println(httpCode);
    if (httpCode > 0) {
      Serial.println(http.getString());
    }
  }
  
  http.end();
}

// Update LCD Display with current readings
void updateLCD() {
  // Debug output every 5 seconds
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
    Serial.print("GPS Valid: ");
    Serial.println(gps.location.isValid() ? "YES" : "NO");
    if (gps.location.isValid()) {
      Serial.print("Lat: ");
      Serial.print(sensorData.latitude, 6);
      Serial.print(" Lng: ");
      Serial.println(sensorData.longitude, 6);
      Serial.print("Speed: ");
      Serial.print(sensorData.speed, 1);
      Serial.println(" km/h");
    }
    Serial.print("Status: ");
    if (isCharging) Serial.println("CHARGING");
    else if (isRiding) Serial.println("RIDING");
    else Serial.println("IDLE");
    Serial.println("\n--- Network Status ---");
    Serial.print("WiFi: ");
    Serial.println(WiFi.status() == WL_CONNECTED ? "CONNECTED" : "DISCONNECTED");
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());
    Serial.print("MAC Address: ");
    Serial.println(macAddress);
    Serial.print("Signal (RSSI): ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");
    Serial.println("======================\n");
    Serial.println("📱 TO CONNECT FROM APP:");
    Serial.print("   1. Connect phone to WiFi: MECH_GF_1\n");
    Serial.print("   2. In app, tap connection banner\n");
    Serial.print("   3. Enter IP: ");
    Serial.println(WiFi.localIP());
    Serial.print("   4. Tap 'Save & Connect'\n");
    Serial.println("======================\n");
    lastDebug = millis();
  }
  
  // First line: Voltage and Current
  char line1[17];
  snprintf(line1, sizeof(line1), "V:%-4.1fV I:%-4.2fA", sensorData.voltage, sensorData.current);
  lcd.setCursor(0, 0);
  lcd.print(line1);
  
  // Second line: GPS or Status
  char line2[17];
  lcd.setCursor(0, 1);
  if (gps.location.isValid()) {
    // Show latitude and longitude
    snprintf(line2, sizeof(line2), "%-6.2f,%-7.2f", sensorData.latitude, sensorData.longitude);
    lcd.print(line2);
  } else {
    // Show status
    if (isCharging) {
      lcd.print("CHARGING        ");
    } else if (isRiding) {
      snprintf(line2, sizeof(line2), "RIDING %-3.0fkm/h  ", sensorData.speed);
      lcd.print(line2);
    } else {
      lcd.print("No GPS Fix      ");
    }
  }
}
