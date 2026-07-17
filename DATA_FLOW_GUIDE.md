# 📡 ESP32/ESP8266 Data Flow Guide

## How the App Gets Data from ESP32

### Communication Architecture

The React Native app communicates with the ESP32 via **HTTP REST API** over WiFi:

```
[React Native App] <--HTTP--> [ESP32 Web Server] <--Sensors--> [Hardware]
     (Client)                    (API Server)                  (ACS712, GPS, etc.)
```

### 1. Connection Flow

#### Step 1: Set ESP32 IP Address
The app needs to know the ESP32's IP address on the local network:

```typescript
// In HomeScreen.tsx or settings
esp32Service.setESP32IP('192.168.1.100'); // Your ESP32's IP
```

#### Step 2: Connect & Start Polling
```typescript
// Automatically called on app start
esp32Service.connect();
```

This starts **automatic polling every 1500ms (1.5 seconds)** to fetch fresh data.

### 2. API Endpoints Used

The ESP32 exposes these REST endpoints:

| Endpoint | Method | Purpose |
|----------|--------|---------|
| `/api/data` | GET | Main sensor data (voltage, current, GPS, status) |
| `/api/stats` | GET | Statistics (total energy, distance, efficiency) |
| `/api/charging` | POST | Control charging relay |
| `/api/relay` | POST | Control motor relay |
| `/api/geofence` | POST/GET/DELETE | Set/get/remove geofencing |
| `/api/rental/status` | GET | Get rental session info |
| `/api/rental/start` | POST | Start rental session |
| `/api/rental/end` | POST | End rental session |
| `/api/health` | GET | Health check |
| `/api/reset` | POST | Reset statistics |

### 3. Primary Data Endpoint: `/api/data`

**Request:**
```javascript
GET http://192.168.1.100/api/data
Headers: {
  'Accept': 'application/json'
}
```

**Response (JSON):**
```json
{
  "voltage": {
    "alternatorVoltage": 0.0,
    "solarVoltage": 0.0,
    "batteryVoltage": 48.5,
    "current": 2.35,
    "power": 113.975,
    "timestamp": 123456
  },
  "gps": {
    "latitude": 12.9715987,
    "longitude": 77.5945627,
    "speed": 15.2
  },
  "batteryPercent": 85.3,
  "temperature": 27.5,
  "isCharging": false,
  "isRiding": true,
  "relay": true,
  "buzzer": false,
  "isInFence": true,
  "geoFenceEnabled": false,
  "timestamp": 123456,
  "macAddress": "24:0A:C4:XX:XX:XX",
  "ipAddress": "192.168.1.100",
  "rentalActive": false,
  "cycleId": "CYCLE_001"
}
```

### 4. How Data Flows in the App

```typescript
// esp32Service.ts - Automatic polling
setInterval(async () => {
  const data = await fetch(`http://${esp32Ip}/api/data`);
  this.emit('data', data); // Send to all listeners
}, 1500);

// HomeScreen.tsx - Receive data
esp32Service.on('data', (data) => {
  setBatteryVoltage(data.voltage.batteryVoltage);
  setCurrent(data.voltage.current);
  setPower(data.voltage.power);
  setGpsLocation({
    latitude: data.gps.latitude,
    longitude: data.gps.longitude
  });
});
```

### 5. Control Commands (App → ESP32)

#### Enable/Disable Motor
```typescript
esp32Service.controlRelay(true);  // Enable motor
esp32Service.controlRelay(false); // Disable motor

// HTTP Request sent:
POST http://192.168.1.100/api/relay
Body: {"enable": true}
```

#### Set Geofence
```typescript
esp32Service.setGeoFence(12.9715, 77.5945, 200);

// HTTP Request:
POST http://192.168.1.100/api/geofence
Body: {
  "enabled": true,
  "latitude": 12.9715,
  "longitude": 77.5945,
  "radius": 200
}
```

---

## ESP8266 vs ESP32 Differences

### Key Differences

| Feature | ESP32 | ESP8266 |
|---------|-------|---------|
| **ADC Resolution** | 12-bit (0-4095) | 10-bit (0-1023) |
| **ADC Pins** | Multiple (GPIO32-39) | Single (A0) |
| **WiFi Library** | `WiFi.h` | `ESP8266WiFi.h` |
| **Web Server** | `WebServer.h` | `ESP8266WebServer.h` |
| **Hardware Serial** | 3 ports | 1 port (uses SoftwareSerial) |
| **Flash** | 4MB+ | 512KB-4MB |
| **RAM** | 520KB | 80KB |
| **CPU** | Dual-core 240MHz | Single-core 80MHz |

### ESP8266 Limitations

⚠️ **Critical Issues for ESP8266:**

1. **Single ADC Pin** - Can only read ONE analog sensor at a time
   - Need analog multiplexer (CD4051) for multiple sensors
   - Or use external ADC module (ADS1115)

2. **Limited RAM** - May struggle with:
   - Multiple simultaneous JSON operations
   - Large web server responses
   - GPS + sensor data processing

3. **Weaker Processing** - Slower response times

---

## ESP8266 Code (Modified Version)

If you **must** use ESP8266, here are the key modifications needed:

### Changes Required:

1. Replace `WiFi.h` → `ESP8266WiFi.h`
2. Replace `WebServer.h` → `ESP8266WebServer.h`
3. Replace `HardwareSerial` → `SoftwareSerial` for GPS
4. Change ADC resolution from 12-bit to 10-bit
5. Use A0 pin for analog reading
6. Add analog multiplexer for multiple sensors

### Critical Code Sections for ESP8266:

```cpp
// ESP8266 includes
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <SoftwareSerial.h>

// Web Server (ESP8266)
ESP8266WebServer server(80);

// GPS with SoftwareSerial
SoftwareSerial gpsSerial(D5, D6); // RX, TX

// ADC - Only ONE analog pin (A0)
const int SENSOR_PIN = A0;
const int ADC_RESOLUTION = 1023; // 10-bit
const float VOLTAGE_REF = 3.3;

// Analog multiplexer control (if using CD4051)
const int MUX_S0 = D1;
const int MUX_S1 = D2;
const int MUX_S2 = D3;

void setup() {
  // No analogReadResolution() on ESP8266
  // Fixed at 10-bit
  
  pinMode(MUX_S0, OUTPUT);
  pinMode(MUX_S1, OUTPUT);
  pinMode(MUX_S2, OUTPUT);
}

// Read from multiplexed sensor
float readMultiplexedSensor(int channel) {
  // Set multiplexer channel (0-7)
  digitalWrite(MUX_S0, channel & 0x01);
  digitalWrite(MUX_S1, (channel >> 1) & 0x01);
  digitalWrite(MUX_S2, (channel >> 2) & 0x01);
  delay(10); // Let signal settle
  
  return analogRead(A0);
}

float readCurrent() {
  const int samples = 20; // Fewer samples due to limited RAM
  long total = 0;
  
  // Read current sensor from multiplexer channel 0
  for (int i = 0; i < samples; i++) {
    total += readMultiplexedSensor(0);
  }
  
  float adcValue = total / (float)samples;
  float voltage = (adcValue / 1023.0) * 3.3;
  float current = (voltage - 1.65) / 0.185;
  
  return abs(current);
}

float readVoltage() {
  // Read voltage sensor from multiplexer channel 1
  long total = 0;
  const int samples = 20;
  
  for (int i = 0; i < samples; i++) {
    total += readMultiplexedSensor(1);
  }
  
  float adcValue = total / (float)samples;
  float voltageOut = (adcValue / 1023.0) * 3.3;
  float acVoltage = voltageOut / 0.0405;
  
  return acVoltage;
}
```

---

## ⚠️ **RECOMMENDATION**

**Stick with ESP32** because:

✅ Better performance  
✅ More GPIO pins  
✅ Multiple ADC channels  
✅ More RAM for JSON processing  
✅ Faster WiFi response  
✅ Dual-core processing  
✅ Code already optimized for it  

**ESP8266 is NOT recommended** for this project due to:
- ❌ Complex sensor multiplexing required
- ❌ Limited RAM may cause crashes
- ❌ Slower API responses
- ❌ Single ADC pin bottleneck

---

## Hardware Wiring

### Current Setup (ESP32):
- **ACS712 Current Sensor** → GPIO 35
- **ZMPT101B Voltage Sensor** → GPIO 34
- **GPS Module RX** → GPIO 16
- **GPS Module TX** → GPIO 17
- **Relay Control** → GPIO 5
- **LED** → GPIO 2
- **LCD (I2C)** → SDA/SCL

### If Using ESP8266:
- **A0** → CD4051 Multiplexer Output
- **D1-D3** → CD4051 Select Pins (S0-S2)
- **CD4051 Inputs:**
  - Channel 0 → ACS712 Current Sensor
  - Channel 1 → ZMPT101B Voltage Sensor
  - (up to 8 analog sensors)
- **D5/D6** → GPS Module (SoftwareSerial)
- **D7** → Relay Control
- **D4** → LED

---

## Network Setup

### ESP32 WiFi Connection:
```cpp
const char* ssid = "MECH_GF_1";
const char* password = "aruba357";
```

### Finding ESP32 IP:
1. **Serial Monitor** - Prints IP on startup
2. **LCD Display** - Shows IP address
3. **Supabase Database** - Auto-updates `current_ip` field

### App Configuration:
```typescript
// Save IP in app
await storageService.saveESP32IP('192.168.1.100');

// Or load from Supabase (automatic)
const cycle = await cycleService.getUserCycle(userId);
const esp32Ip = cycle.current_ip;
```

---

## Troubleshooting

### "Cannot connect to ESP32"
1. ✅ Phone and ESP32 on same WiFi network
2. ✅ Check ESP32 IP in Serial Monitor
3. ✅ Try `http://192.168.1.100/api/health`
4. ✅ Disable mobile data (use WiFi only)
5. ✅ Check firewall settings

### "Data timeout"
- Reduce polling interval (increase from 1500ms to 3000ms)
- Check WiFi signal strength
- Reduce JSON payload size

### Security
- MAC address verification prevents wrong device connection
- HTTPS not used (local network only)
- Supabase for authentication & authorization

---

## Summary

**Data Flow:**
1. ESP32 reads sensors every 500ms
2. Stores latest values in `sensorData` struct
3. Web server responds to `/api/data` requests
4. App polls every 1500ms via HTTP GET
5. App displays data in real-time

**API Communication:**
- Protocol: HTTP REST
- Format: JSON
- Frequency: 1.5 seconds
- Port: 80

**For ESP8266:** Not recommended, but possible with hardware multiplexer and code modifications.
