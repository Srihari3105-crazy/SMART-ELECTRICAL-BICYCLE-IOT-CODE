# ESP32 E-Cycle Monitor Setup Guide

## Hardware Requirements

### Current Setup (Available Now)
- **ESP32 Development Board** (ESP32-WROOM-32 or similar)
- **Current Sensor**: ACS712 (20A or 30A variant)
  - VCC → 5V (or 3.3V depending on module)
  - GND → GND
  - OUT → GPIO34 (ADC1_CH6)

### Future Additions (Not Available Yet)
- **Voltage Sensor**: Voltage divider or dedicated voltage sensor module
- **Temperature Sensor**: DS18B20, DHT22, or BMP280
- **GPS Module**: NEO-6M or NEO-7M
- **Charging Relay**: For remote charging control

## Wiring Diagram

### Current Sensor (ACS712)
```
ACS712          ESP32
------          -----
VCC     →       5V (or 3.3V)
GND     →       GND
OUT     →       GPIO34

Battery/Motor Current flows through ACS712
```

### Pin Assignments
```
GPIO34  - Current Sensor (Analog Input)
GPIO2   - Built-in LED (Status Indicator)

// Reserved for future use:
GPIO35  - Voltage Sensor (Analog Input)
GPIO4   - Temperature Sensor (DS18B20 OneWire)
GPIO16  - GPS RX
GPIO17  - GPS TX
GPIO5   - Charging Relay Control
```

## Software Setup

### 1. Install Arduino IDE
Download from: https://www.arduino.cc/en/software

### 2. Install ESP32 Board Support
1. Open Arduino IDE
2. Go to **File → Preferences**
3. Add to "Additional Board Manager URLs":
   ```
   https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
   ```
4. Go to **Tools → Board → Board Manager**
5. Search for "ESP32" and install "esp32 by Espressif Systems"

### 3. Install Required Libraries
Go to **Sketch → Include Library → Manage Libraries** and install:
- **ArduinoJson** (by Benoit Blanchon) - v6.x

### 4. Configure the Code
Edit `esp32_ecycle.ino` and update:
```cpp
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";
```

### 5. Upload to ESP32
1. Connect ESP32 via USB
2. Select **Tools → Board → ESP32 Dev Module**
3. Select **Tools → Port** → (Your ESP32 COM port)
4. Click **Upload** button

## Calibrating Current Sensor

### ACS712 Calibration
1. Disconnect all loads from the current sensor
2. Read the zero-current voltage (should be ~2.5V for 5V module, ~1.65V for 3.3V module)
3. Update `ZERO_CURRENT_VOLTAGE` in the code
4. Connect a known load and verify readings

### Sensitivity Values
- ACS712-5A: 185 mV/A → `SENSITIVITY = 0.185`
- ACS712-20A: 100 mV/A → `SENSITIVITY = 0.100`
- ACS712-30A: 66 mV/A → `SENSITIVITY = 0.066`

## Testing

### 1. Serial Monitor Test
1. Open **Tools → Serial Monitor**
2. Set baud rate to **115200**
3. You should see:
   - WiFi connection status
   - IP address
   - Sensor readings

### 2. API Test
Once connected to WiFi, test endpoints:

```bash
# Get current sensor data
curl http://ESP32_IP_ADDRESS/api/data

# Get statistics
curl http://ESP32_IP_ADDRESS/api/stats

# Health check
curl http://ESP32_IP_ADDRESS/api/health

# Reset statistics
curl -X POST http://ESP32_IP_ADDRESS/api/reset
```

### 3. Mobile App Test
1. Update `ESP32_IP` in `src/services/esp32Service.ts`
2. Make sure phone and ESP32 are on the same WiFi network
3. Launch the React Native app

## API Endpoints

### GET /api/data
Returns real-time sensor data:
```json
{
  "current": 2.5,
  "voltage": 48.0,
  "power": 120.0,
  "batteryPercent": 85.5,
  "temperature": 25.0,
  "latitude": 28.6139,
  "longitude": 77.2090,
  "speed": 25.0,
  "isCharging": false,
  "isRiding": true,
  "timestamp": 123456
}
```

### GET /api/stats
Returns accumulated statistics:
```json
{
  "totalEnergy": 150.5,
  "totalDistance": 12.5,
  "efficiency": 8.3,
  "uptime": 3600
}
```

### GET /api/health
Returns system health:
```json
{
  "status": "ok",
  "uptime": 3600,
  "freeHeap": 250000,
  "wifiRSSI": -45
}
```

## Troubleshooting

### Current Readings are Zero
- Check wiring connections
- Verify current is actually flowing through the sensor
- Check `ZERO_CURRENT_VOLTAGE` calibration
- Ensure ADC pin is correct (GPIO34)

### WiFi Not Connecting
- Verify SSID and password
- Check WiFi signal strength
- Try AP mode: Connect to "ECycle-ESP32" (password: 12345678)

### Noisy Current Readings
- Increase number of samples in `readCurrent()`
- Add capacitor (0.1µF - 10µF) across sensor output
- Adjust dead zone threshold
- Keep sensor wiring away from power lines

### App Can't Connect
- Verify ESP32 IP address
- Check firewall settings
- Ensure phone and ESP32 are on same network
- Test endpoints with curl first

## Next Steps

1. **Voltage Sensor**: Add voltage divider circuit for accurate battery voltage
2. **Temperature Sensor**: Add DS18B20 for motor/battery temperature
3. **GPS Module**: Add NEO-6M for speed and location tracking
4. **Relay Module**: Add for remote charging control
5. **SD Card**: Log data for historical analysis
6. **OLED Display**: Add local display for quick readings

## Safety Notes

⚠️ **Important Safety Guidelines:**
- Use appropriate wire gauge for high currents
- Ensure proper insulation on all connections
- Monitor temperature during operation
- Use fuses for overcurrent protection
- Don't exceed current sensor ratings
- Double-check polarity before powering on
