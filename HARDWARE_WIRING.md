# E-Cycle Hardware Wiring Guide

## Components Required

1. **ESP32 Development Board**
2. **ZMPT101B AC Voltage Sensor**
3. **ACS712 Current Sensor** (5A, 20A, or 30A variant)
4. **NEO-6M GPS Module**
5. **16x2 I2C LCD Display**
6. **Relay Module** (5V)
7. **Connecting Wires**

## Pin Connections

### ESP32 Pinout

```
┌─────────────────────────────────┐
│         ESP32 DevKit V1         │
├─────────────────────────────────┤
│ GPIO34 → ZMPT101B (Voltage)     │
│ GPIO35 → ACS712 (Current)       │
│ GPIO16 (RX2) → GPS TX           │
│ GPIO17 (TX2) → GPS RX           │
│ GPIO21 (SDA) → LCD SDA          │
│ GPIO22 (SCL) → LCD SCL          │
│ GPIO5  → Relay IN               │
│ GPIO2  → Built-in LED           │
│                                 │
│ 3.3V → Sensors VCC              │
│ GND  → All Grounds              │
└─────────────────────────────────┘
```

## Detailed Connections

### 1. ZMPT101B Voltage Sensor
```
ZMPT101B          ESP32
────────────────────────
VCC     →         3.3V
GND     →         GND
OUT     →         GPIO34
```
- **Purpose**: Measures AC voltage from battery/alternator
- **Output**: Analog voltage (0-3.3V)
- **Calibration**: Factor = 0.0405

### 2. ACS712 Current Sensor
```
ACS712            ESP32
────────────────────────
VCC     →         5V (or 3.3V)
GND     →         GND
OUT     →         GPIO35
```
- **Purpose**: Measures current consumption
- **Variants**:
  - ACS712-5A: Sensitivity = 0.185 V/A
  - ACS712-20A: Sensitivity = 0.100 V/A
  - ACS712-30A: Sensitivity = 0.066 V/A
- **Zero Point**: 1.65V (at 0A)

### 3. NEO-6M GPS Module
```
GPS Module        ESP32
────────────────────────
VCC     →         3.3V
GND     →         GND
TX      →         GPIO16 (RX2)
RX      →         GPIO17 (TX2)
```
- **Purpose**: Provides location and speed data
- **Baud Rate**: 9600
- **Protocol**: NMEA

### 4. I2C LCD Display (16x2)
```
LCD Module        ESP32
────────────────────────
VCC     →         5V
GND     →         GND
SDA     →         GPIO21
SCL     →         GPIO22
```
- **I2C Address**: 0x27 (or 0x3F)
- **Purpose**: Local display of voltage, current, GPS

### 5. Relay Module
```
Relay Module      ESP32
────────────────────────
VCC     →         5V
GND     →         GND
IN      →         GPIO5
COM     →         Motor Power +
NO      →         Motor Controller
```
- **Purpose**: Remote motor disable/enable
- **Control**: Active LOW (some modules) or HIGH

## Sensor Calibration

### Current Sensor (ACS712)
1. **No Load Test**: With no current flowing, read the output voltage
2. **Zero Point**: Should be approximately 1.65V (Vcc/2)
3. **Adjust**: Modify `ACS_SENSITIVITY` in code based on your module:
   ```cpp
   const float ACS_SENSITIVITY = 0.185; // For 5A module
   // const float ACS_SENSITIVITY = 0.100; // For 20A module
   // const float ACS_SENSITIVITY = 0.066; // For 30A module
   ```

### Voltage Sensor (ZMPT101B)
1. **Known Voltage Test**: Connect to a known AC voltage source
2. **Read Output**: Note the ADC reading
3. **Calculate Calibration**:
   ```
   VOLTAGE_CALIBRATION = ADC_Voltage / Actual_Voltage
   ```
4. **Current Value**: 0.0405 (adjust as needed)

### GPS Module
1. **Satellite Fix**: Wait 30-60 seconds outdoors for initial fix
2. **Valid Data**: Check `gps.location.isValid()` returns true
3. **LED Indicator**: GPS module LED should blink when locked

## LCD Display Format

### Normal Operation
```
┌────────────────┐
│V:48.2V I:2.45A │  ← Line 1: Voltage & Current
│13.054,80.072   │  ← Line 2: GPS Coordinates
└────────────────┘
```

### No GPS Fix
```
┌────────────────┐
│V:48.2V I:2.45A │
│No GPS Fix      │
└────────────────┘
```

### Charging Status
```
┌────────────────┐
│V:52.1V I:0.85A │
│CHARGING        │
└────────────────┘
```

### Riding Status
```
┌────────────────┐
│V:46.8V I:3.12A │
│RIDING 25km/h   │
└────────────────┘
```

## Power Supply

### Recommended Setup
- **ESP32**: 5V/1A from USB or battery
- **Sensors**: 3.3V from ESP32 regulator
- **LCD**: 5V (has onboard regulator)
- **GPS**: 3.3V (sensitive to voltage)
- **Relay**: 5V coil voltage

### Battery Connection
```
Battery (+) → Voltage Sensor Input
Battery (-) → GND
Current Sensor → In series with motor
```

## Testing Procedure

### 1. Initial Power-On
- [ ] LCD displays "E-Cycle Monitor"
- [ ] Serial monitor shows MAC address
- [ ] WiFi connects successfully

### 2. Sensor Tests
- [ ] Voltage reading shows battery voltage
- [ ] Current reading shows motor draw
- [ ] GPS gets satellite fix (outdoors)
- [ ] LCD updates every 500ms

### 3. Network Tests
- [ ] Web server responds at ESP32 IP
- [ ] /api/data returns JSON with all sensors
- [ ] Mobile app connects successfully
- [ ] Supabase receives IP updates

### 4. Control Tests
- [ ] Relay can be toggled from app
- [ ] Motor enable/disable works
- [ ] GPS coordinates are accurate

## Troubleshooting

### LCD Not Working
- Check I2C address (try 0x3F if 0x27 fails)
- Verify SDA/SCL connections
- Check contrast adjustment (potentiometer on back)

### Current Reading Always Zero
- Check ACS712 connections
- Verify current is actually flowing
- Adjust sensitivity constant in code

### Voltage Reading Incorrect
- Recalibrate VOLTAGE_CALIBRATION factor
- Check ZMPT101B connections
- Test with known voltage source

### GPS Not Getting Fix
- Move outdoors with clear sky view
- Wait 1-2 minutes for first fix
- Check TX/RX connections (they should be crossed)
- Verify baud rate is 9600

### WiFi Not Connecting
- Check SSID and password
- Verify 2.4GHz network (ESP32 doesn't support 5GHz)
- Check signal strength

## Safety Notes

⚠️ **IMPORTANT SAFETY WARNINGS**

1. **High Voltage**: ZMPT101B measures AC voltage - ensure proper insulation
2. **Current Path**: ACS712 must be in series with load - do not short circuit
3. **Polarity**: Observe correct polarity for all sensors
4. **Waterproofing**: Protect electronics from water/moisture
5. **Fusing**: Add appropriate fuses to protect circuits
6. **Testing**: Test at low voltage/current before full deployment

## Sample Output

### Serial Monitor
```
=== E-Cycle Monitor Starting ===
================================
ESP32 MAC Address: AA:BB:CC:DD:EE:FF
** Place this MAC on device sticker **
================================

Current sensor offset: 2048.3
GPS Module initialized
✓ WiFi Connected Successfully!
IP Address: 192.168.1.100
HTTP server started

Voltage: 48.25V | Current: 2.45A | Power: 118.21W
GPS: 13.054293, 80.072702 | Speed: 24.5 km/h
✓ IP updated in Supabase
```

## Next Steps

After successful wiring:
1. Upload the `esp32_ecycle.ino` code
2. Note the MAC address from Serial Monitor
3. Register cycle in mobile app with this MAC
4. Test all sensors and controls
5. Mount securely on e-cycle frame
6. Connect to battery and motor controller

## Support

For issues or questions:
- Check Serial Monitor for debug output
- Verify all connections match this guide
- Test each sensor individually
- Review ESP32_SETUP.md for software setup
