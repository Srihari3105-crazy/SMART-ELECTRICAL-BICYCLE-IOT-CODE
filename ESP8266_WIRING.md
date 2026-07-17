# ESP8266 Hardware Wiring Guide

## ⚠️ Important Notice

**ESP32 is HIGHLY RECOMMENDED** for this project.  
ESP8266 requires additional hardware (analog multiplexer) and has performance limitations.

---

## Components Required for ESP8266

### Main Components
- **NodeMCU ESP8266** (or similar)
- **CD4051 Analog Multiplexer** (8-channel)
- **ACS712 Current Sensor** (5A/20A/30A version)
- **ZMPT101B AC Voltage Sensor**
- **NEO-6M GPS Module**
- **LCD 16x2 I2C Display**
- **5V Relay Module** (for motor control)
- **LED** (indicator)
- **Breadboard & Jumper Wires**

### Why Analog Multiplexer?

ESP8266 has **only ONE analog pin (A0)** but we need to read multiple analog sensors:
- Current sensor (ACS712)
- Voltage sensor (ZMPT101B)
- (Future: temperature, light sensors, etc.)

The **CD4051** multiplexer allows switching between 8 analog inputs using 3 digital control pins.

---

## ESP8266 Wiring Diagram

### CD4051 Multiplexer Connections

```
CD4051 Pin Layout:
┌─────────────┐
│  CD4051     │
│             │
│ C0 ○ ○ VCC  │  (VCC → 3.3V)
│ C1 ○ ○ S0   │  (S0 → D1)
│ C2 ○ ○ S1   │  (S1 → D2)
│ C3 ○ ○ S2   │  (S2 → D3)
│ C4 ○ ○ GND  │  (GND → GND)
│ C5 ○ ○ INH  │  (INH → GND, always enabled)
│ C6 ○ ○ VEE  │  (VEE → GND)
│ C7 ○ ○ COM  │  (COM → A0, analog output)
└─────────────┘

Channel Usage:
C0 (Channel 0) ← ACS712 Current Sensor output
C1 (Channel 1) ← ZMPT101B Voltage Sensor output
C2 (Channel 2) ← Available for future sensors
C3 (Channel 3) ← Available
C4-C7          ← Available
```

### Full Wiring Table

| Component | Component Pin | → | ESP8266 Pin | Notes |
|-----------|---------------|---|-------------|-------|
| **CD4051 Multiplexer** |
| CD4051 | VCC | → | 3.3V | Power supply |
| CD4051 | GND | → | GND | Ground |
| CD4051 | S0 (Select 0) | → | D1 (GPIO5) | Channel select bit 0 |
| CD4051 | S1 (Select 1) | → | D2 (GPIO4) | Channel select bit 1 |
| CD4051 | S2 (Select 2) | → | D3 (GPIO0) | Channel select bit 2 |
| CD4051 | INH (Inhibit) | → | GND | Always enabled |
| CD4051 | VEE | → | GND | Ground |
| CD4051 | COM (Output) | → | A0 | Analog output to ESP8266 |
| **Current Sensor (ACS712)** |
| ACS712 | VCC | → | 5V | Needs 5V for accuracy |
| ACS712 | GND | → | GND | Ground |
| ACS712 | OUT | → | CD4051 C0 | Analog output to multiplexer |
| **Voltage Sensor (ZMPT101B)** |
| ZMPT101B | VCC | → | 5V | Power supply |
| ZMPT101B | GND | → | GND | Ground |
| ZMPT101B | OUT | → | CD4051 C1 | Analog output to multiplexer |
| **GPS Module (NEO-6M)** |
| GPS | VCC | → | 3.3V | **Important: 3.3V only!** |
| GPS | GND | → | GND | Ground |
| GPS | TX | → | D5 (GPIO14) | GPS TX → ESP RX (SoftwareSerial) |
| GPS | RX | → | D6 (GPIO12) | GPS RX → ESP TX (SoftwareSerial) |
| **LCD Display (I2C)** |
| LCD | VCC | → | 5V | Power supply |
| LCD | GND | → | GND | Ground |
| LCD | SDA | → | D2 (GPIO4) | I2C Data |
| LCD | SCL | → | D1 (GPIO5) | I2C Clock |
| **Relay Module** |
| Relay | VCC | → | 5V | Power supply |
| Relay | GND | → | GND | Ground |
| Relay | IN | → | D7 (GPIO13) | Control signal |
| **LED Indicator** |
| LED | Anode (+) | → | D4 (GPIO2) | Through 220Ω resistor |
| LED | Cathode (-) | → | GND | Ground |

---

## Pin Summary (NodeMCU)

```
NodeMCU ESP8266 Pin Usage:
┌─────────────────────────────────┐
│                                 │
│  A0  ← CD4051 COM (analog out)  │
│  D1  → CD4051 S0 / LCD SCL      │
│  D2  → CD4051 S1 / LCD SDA      │
│  D3  → CD4051 S2                │
│  D4  → LED Indicator            │
│  D5  → GPS RX (SoftwareSerial)  │
│  D6  → GPS TX (SoftwareSerial)  │
│  D7  → Relay Control            │
│  D8  ← (Reserved)               │
│                                 │
│  3.3V → GPS VCC                 │
│  5V   → Sensors, LCD, Relay     │
│  GND  → Common Ground           │
│                                 │
└─────────────────────────────────┘
```

---

## ⚠️ Critical Pin Conflicts

### Problem: I2C (LCD) and Multiplexer Share Pins!

The default I2C pins (D1/D2) conflict with multiplexer select pins.

### Solution Options:

#### Option A: Use Software I2C (Recommended)
Use different pins for I2C LCD:
```cpp
#include <SoftwareWire.h>
SoftwareWire myWire(D6, D7); // SDA, SCL
LiquidCrystal_I2C lcd(0x27, 16, 2, &myWire);
```

Then remap:
- D6 (GPIO12) → LCD SDA
- D7 (GPIO13) → LCD SCL
- D8 (GPIO15) → Relay Control

#### Option B: Remove LCD Display
Skip LCD to simplify wiring:
```cpp
// Comment out LCD code in setup()
```

#### Option C: Use I2C Multiplexer (TCA9548A)
Add another multiplexer for I2C devices (complex).

---

## Power Supply Recommendations

### Voltage Requirements
- **ESP8266**: 3.3V (170-200mA typical, 300mA peak)
- **GPS Module**: 3.3V (50-100mA)
- **LCD**: 5V (100-200mA with backlight)
- **Sensors**: 5V (10-20mA each)
- **Relay**: 5V (70-100mA when activated)

### Power Options

#### Option 1: USB Power (Development)
```
[USB 5V] → [NodeMCU Vin (5V input)]
          ↓
     (Internal regulator converts to 3.3V)
```
**Limitation**: USB provides ~500mA max

#### Option 2: External 5V Supply (Production)
```
[5V 2A Power Supply] → [Buck Converter] → [NodeMCU Vin]
                     ↓
              [Sensors, LCD, Relay]
```
**Recommended**: 5V 2A power adapter with good regulation

#### Option 3: Battery Powered
```
[48V E-Cycle Battery] → [DC-DC Buck Converter (48V→5V)] → [ESP8266 System]
```
**Important**: Use isolated buck converter to prevent noise

---

## Circuit Diagram (Text)

```
                        ┌─────────────────┐
                        │  ESP8266        │
                        │  NodeMCU        │
                        └─────────────────┘
                               │
          ┌────────────────────┼────────────────────┐
          │                    │                    │
          ▼                    ▼                    ▼
    ┌──────────┐        ┌──────────┐        ┌──────────┐
    │ CD4051   │        │   GPS    │        │   LCD    │
    │  Mux     │        │  Module  │        │  16x2    │
    └──────────┘        └──────────┘        └──────────┘
          │
     C0   │   C1
     │    │   │
     ▼    │   ▼
  ┌─────┐ │ ┌─────┐
  │ACS  │ │ │ZMPT │
  │712  │ │ │101B │
  └─────┘ │ └─────┘
          │
          ▼
     ┌─────────┐
     │  Relay  │ ← Motor Control
     └─────────┘
```

---

## Calibration & Testing

### 1. Test Multiplexer Switching
```cpp
// Upload test sketch to verify multiplexer
void loop() {
  for (int ch = 0; ch < 2; ch++) {
    int value = readMultiplexedChannel(ch);
    Serial.print("Ch");
    Serial.print(ch);
    Serial.print(": ");
    Serial.println(value);
    delay(500);
  }
}
```

### 2. Calibrate Current Sensor
- Disconnect current sensor from circuit
- Run calibration in setup()
- Note the offset value (should be ~512 for 10-bit ADC)

### 3. Test GPS
- Power GPS outdoors
- Wait for satellite fix (LED should blink)
- Check Serial Monitor for NMEA sentences

### 4. Verify I2C LCD
```cpp
lcd.init();
lcd.backlight();
lcd.setCursor(0, 0);
lcd.print("Test");
```

---

## Common Issues & Solutions

### Issue: ESP8266 keeps resetting
**Cause**: Not enough power or watchdog timeout  
**Solution**: 
- Use 5V 2A power supply
- Add `yield()` in loops
- Reduce sensor sampling frequency

### Issue: Multiplexer not switching
**Cause**: Incorrect wiring or timing  
**Solution**:
- Check S0/S1/S2 connections
- Increase `delayMicroseconds(100)` to 500
- Verify 3.3V on VCC pin

### Issue: GPS not getting fix
**Cause**: Indoor location or antenna issue  
**Solution**:
- Test outdoors with clear sky view
- Check GPS antenna connection
- Verify 3.3V power (NOT 5V!)

### Issue: LCD not displaying
**Cause**: I2C address or wiring  
**Solution**:
- Run I2C scanner sketch to find address
- Try addresses: 0x27, 0x3F
- Check SDA/SCL connections

### Issue: Sensors give noisy readings
**Cause**: Interference or poor grounding  
**Solution**:
- Use common ground for all components
- Add 100nF capacitors near sensor outputs
- Shield analog wires
- Keep sensor wires away from relay/motor wires

---

## Advantages of ESP32 Over ESP8266

| Feature | ESP8266 | ESP32 |
|---------|---------|-------|
| **Analog Inputs** | 1 (needs mux) | 18 channels |
| **ADC Resolution** | 10-bit | 12-bit |
| **RAM** | 80KB | 520KB |
| **CPU Cores** | 1 | 2 (dual-core) |
| **Processing** | Slow | Fast |
| **Hardware Serial** | 1 | 3 |
| **Stability** | Moderate | Excellent |
| **Price** | $2-3 | $3-5 |

**Verdict**: Spend $2 more, save hours of debugging! 🚀

---

## Shopping List (ESP8266 Setup)

- [ ] NodeMCU ESP8266 × 1
- [ ] CD4051 Multiplexer × 1
- [ ] ACS712 Current Sensor (20A) × 1
- [ ] ZMPT101B Voltage Sensor × 1
- [ ] NEO-6M GPS Module × 1
- [ ] LCD 16x2 I2C × 1
- [ ] 5V Relay Module × 1
- [ ] LED (5mm) × 1
- [ ] Resistor 220Ω × 1
- [ ] Breadboard × 1
- [ ] Jumper Wires × 20
- [ ] 5V 2A Power Supply × 1
- [ ] USB Cable (Micro-USB) × 1

**Estimated Cost**: $15-25 USD

---

## Next Steps

1. ✅ Assemble hardware on breadboard
2. ✅ Upload `esp8266_ecycle.ino` code
3. ✅ Test each sensor individually
4. ✅ Calibrate sensors
5. ✅ Test web server endpoints
6. ✅ Connect React Native app
7. ✅ Deploy to e-cycle

**Need help?** Check `DATA_FLOW_GUIDE.md` for software details.
