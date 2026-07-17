# E-Cycle Rental System - Complete Setup Guide

## 🎉 What's Been Implemented

### ✅ ESP32 Firmware
- Rental session management with start/end tracking
- Live cost calculation ($2/minute default rate)
- Distance and duration tracking
- GPS location updates during rental
- Automatic motor control (enable/disable)
- RFID scanner placeholder (ready for RC522 module)

**New API Endpoints:**
```
GET  /api/rental/status    - Check active rental
POST /api/rental/start     - Start rental session
POST /api/rental/end       - End rental & calculate cost
GET  /api/rfid/scan        - Scan RFID card (when hardware added)
```

### ✅ React Native App
**New Screens:**
1. **RentalScreen** - Active rental monitoring with live timer & cost
2. **AvailableCyclesScreen** - Browse and select available cycles
3. **RFIDRegistrationScreen** - Admin tool to register RFID cards

**New Service:**
- `rentalService.ts` - Complete API integration (mock mode enabled)

**Navigation:**
- Added Rental tab in bottom navigation
- Stack navigation for rental flow
- Quick rental button on home screen

---

## 🔧 For Your Software Team

### Backend API Endpoints to Implement

```typescript
// Authentication
POST /api/auth/register
  Body: { name, email, phone, password }
  Response: { userId, token }

POST /api/auth/login
  Body: { email, password }
  Response: { userId, token, user }

// User Management
GET /api/users/profile
  Headers: Authorization: Bearer <token>
  Response: { id, name, email, phone, balance, rfidUid }

PUT /api/users/profile
  Body: { name, phone }
  Response: { success }

// RFID Management
POST /api/rfid/register
  Body: { userId, rfidUid }
  Response: { success }

GET /api/rfid/validate
  Query: rfidUid
  Response: { valid, userId, userName }

DELETE /api/rfid/:userId
  Response: { success }

// Cycle Management
GET /api/cycles/available
  Response: [{ id, cycleId, available, batteryPercent, location, lastSeen }]

POST /api/cycles/register
  Body: { cycleId, esp32Id }
  Response: { success }

PUT /api/cycles/:id/status
  Body: { latitude, longitude, batteryPercent, isRiding }
  Response: { success }

// Rental Management
POST /api/rental/create
  Body: { userId, cycleId, startTime, durationSeconds, finalCost, distanceTraveled }
  Response: { rentalId }

GET /api/rental/history
  Query: userId
  Response: [{ id, cycleId, startTime, endTime, cost, distance }]

GET /api/rental/active
  Query: userId
  Response: { rentalId, cycleId, startTime, currentCost } | null

// Payment
POST /api/payment/charge
  Body: { rentalId, amount }
  Response: { success, transactionId }

POST /api/wallet/topup
  Body: { userId, amount, paymentMethod }
  Response: { success, newBalance }

GET /api/wallet/balance
  Query: userId
  Response: { balance }
```

### Database Schema (Recommended)

```sql
-- Users Table
CREATE TABLE users (
    id VARCHAR(50) PRIMARY KEY,
    name VARCHAR(100) NOT NULL,
    email VARCHAR(100) UNIQUE NOT NULL,
    phone VARCHAR(20),
    password_hash VARCHAR(255) NOT NULL,
    rfid_uid VARCHAR(50) UNIQUE,
    balance DECIMAL(10,2) DEFAULT 0,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    updated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Cycles Table
CREATE TABLE cycles (
    id VARCHAR(50) PRIMARY KEY,
    cycle_id VARCHAR(50) UNIQUE NOT NULL,
    esp32_id VARCHAR(50) NOT NULL,
    status ENUM('available', 'in_use', 'maintenance') DEFAULT 'available',
    battery_percent INT,
    latitude DECIMAL(10,7),
    longitude DECIMAL(10,7),
    last_seen TIMESTAMP,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Rentals Table
CREATE TABLE rentals (
    id VARCHAR(50) PRIMARY KEY,
    user_id VARCHAR(50) REFERENCES users(id),
    cycle_id VARCHAR(50) REFERENCES cycles(id),
    start_time TIMESTAMP NOT NULL,
    end_time TIMESTAMP,
    duration_seconds INT,
    distance_km DECIMAL(8,2),
    rate_per_minute DECIMAL(5,2),
    final_cost DECIMAL(10,2),
    start_latitude DECIMAL(10,7),
    start_longitude DECIMAL(10,7),
    end_latitude DECIMAL(10,7),
    end_longitude DECIMAL(10,7),
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Payments Table
CREATE TABLE payments (
    id VARCHAR(50) PRIMARY KEY,
    user_id VARCHAR(50) REFERENCES users(id),
    rental_id VARCHAR(50) REFERENCES rentals(id),
    amount DECIMAL(10,2) NOT NULL,
    payment_method VARCHAR(50),
    status ENUM('pending', 'completed', 'failed') DEFAULT 'pending',
    transaction_id VARCHAR(100),
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Wallet Transactions Table
CREATE TABLE wallet_transactions (
    id VARCHAR(50) PRIMARY KEY,
    user_id VARCHAR(50) REFERENCES users(id),
    type ENUM('credit', 'debit') NOT NULL,
    amount DECIMAL(10,2) NOT NULL,
    balance_after DECIMAL(10,2) NOT NULL,
    description VARCHAR(255),
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);
```

### Connecting Your Backend

In your app code, update `src/services/rentalService.ts`:

```typescript
// Change this line:
rentalService.setBackendURL('https://your-api-url.com');
```

The service will automatically switch from mock mode to real API calls.

---

## 🔌 Hardware Setup (Optional - For RFID)

### RC522 RFID Module Connection to ESP32:
```
RC522 Pin → ESP32 Pin
SDA       → GPIO 21
SCK       → GPIO 18
MOSI      → GPIO 23
MISO      → GPIO 19
RST       → GPIO 22
3.3V      → 3.3V
GND       → GND
```

### Arduino Libraries Needed:
```cpp
#include <SPI.h>
#include <MFRC522.h>

#define RST_PIN 22
#define SS_PIN  21

MFRC522 rfid(SS_PIN, RST_PIN);
```

### Update ESP32 Code:
Add RFID reading code to `handleRFIDScan()` function in `esp32_ecycle.ino`

---

## 🚀 Testing the System

### 1. Test Rental Flow (Without Backend)
```bash
# Start ESP32 with uploaded code
# Open React Native app
npx expo start

# Navigate to: Home → Rental Tab → Browse Cycles
# Select a cycle → Start Rental
# View live timer, cost, GPS in Rental screen
# End rental to see final stats
```

### 2. Test RFID Registration
```bash
# Navigate to: Home → RFID Card Registration
# Click "Scan RFID Card" (will show placeholder message)
# Enter User ID and Name
# Click Register (saves to mock data)
```

### 3. Test with Your Backend
```bash
# Update rentalService.setBackendURL('YOUR_API')
# Replace mock data functions with real API calls
# Test authentication flow
# Test rental creation and payment
```

---

## 📱 App Features Summary

### For Users:
- ✅ Browse available cycles nearby
- ✅ Start rental with one tap
- ✅ Live tracking: timer, cost, distance, GPS
- ✅ End rental and view final cost
- ✅ View rental history (when backend connected)
- ✅ RFID card authentication (hardware required)

### For Admins:
- ✅ Register RFID cards to users
- ✅ View registered cards list
- ✅ Monitor cycle status and location
- ✅ Real-time cycle tracking via ESP32

### For Developers:
- ✅ Complete REST API specification
- ✅ Database schema recommendations
- ✅ Mock mode for testing without backend
- ✅ TypeScript types for all data structures
- ✅ Ready for production backend integration

---

## 🎯 Next Steps Priority

1. **Backend Team:**
   - Implement authentication API
   - Create database tables
   - Build rental management endpoints
   - Add payment gateway integration

2. **Frontend Team:**
   - Connect authentication screens
   - Add user registration/login
   - Integrate payment UI
   - Add user profile screen

3. **Hardware Team:**
   - Connect RC522 RFID module
   - Test RFID card reading
   - Install on physical e-cycles
   - Deploy ESP32 units

4. **DevOps:**
   - Deploy backend API server
   - Set up database (PostgreSQL/MySQL)
   - Configure SSL certificates
   - Set up monitoring

---

## 🐛 Troubleshooting

**App shows "ESP32 Not Configured":**
- Go to Home screen → Tap connection banner
- Enter ESP32 IP address (e.g., 172.31.98.91)
- Click "Save & Connect"

**Rental errors:**
- Ensure ESP32 is powered on and connected to WiFi
- Check ESP32 serial monitor for IP address
- Test ESP32 API: `curl http://ESP32_IP/api/rental/status`

**RFID not working:**
- Hardware not connected yet (placeholder endpoint)
- Add RC522 module and update ESP32 code
- Test with RFID library examples first

---

## 📞 Support

For questions or issues:
1. Check ESP32 serial monitor for debug logs
2. Check React Native console for app errors
3. Test ESP32 endpoints with curl/Postman
4. Review this guide for backend API specs

**Happy Building! 🚀**
