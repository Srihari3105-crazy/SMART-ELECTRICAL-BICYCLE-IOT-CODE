-- ====================================
-- E-CYCLE RENTAL SYSTEM - COMPLETE DATABASE SCHEMA
-- For: Mobile App + Admin Dashboard
-- Database: Supabase
-- Run all queries in Supabase SQL Editor
-- ====================================

-- ====================================
-- SECTION 1: EXTENSIONS & SETUP
-- ====================================

CREATE EXTENSION IF NOT EXISTS "uuid-ossp";

-- ====================================
-- SECTION 2: USERS TABLE
-- ====================================

CREATE TABLE IF NOT EXISTS users (
    id UUID PRIMARY KEY DEFAULT uuid_generate_v4(),
    name VARCHAR(100) NOT NULL,
    email VARCHAR(100) UNIQUE NOT NULL,
    phone VARCHAR(20),
    rfid_uid VARCHAR(50) UNIQUE,
    balance DECIMAL(10,2) DEFAULT 0,
    role VARCHAR(50) DEFAULT 'user',
    created_at TIMESTAMPTZ DEFAULT NOW(),
    updated_at TIMESTAMPTZ DEFAULT NOW()
);

-- ====================================
-- SECTION 3: CYCLES TABLE
-- ====================================

CREATE TABLE IF NOT EXISTS cycles (
    id UUID PRIMARY KEY DEFAULT uuid_generate_v4(),
    cycle_id VARCHAR(50) UNIQUE NOT NULL,
    esp32_id VARCHAR(50) NOT NULL,
    mac_address VARCHAR(100) UNIQUE,
    current_ip TEXT,
    status VARCHAR(20) DEFAULT 'available' CHECK (status IN ('available', 'in_use', 'maintenance')),
    battery_percent INT CHECK (battery_percent >= 0 AND battery_percent <= 100),
    latitude DECIMAL(10,7),
    longitude DECIMAL(10,7),
    speed DECIMAL(8,2) DEFAULT 0,
    temperature INT DEFAULT 0,
    is_riding BOOLEAN DEFAULT FALSE,
    is_charging BOOLEAN DEFAULT FALSE,
    relay_enabled BOOLEAN DEFAULT TRUE,
    last_seen TIMESTAMPTZ,
    created_at TIMESTAMPTZ DEFAULT NOW()
);

-- ====================================
-- SECTION 4: RENTALS TABLE
-- ====================================

CREATE TABLE IF NOT EXISTS rentals (
    id UUID PRIMARY KEY DEFAULT uuid_generate_v4(),
    user_id UUID REFERENCES users(id) ON DELETE CASCADE,
    cycle_id UUID REFERENCES cycles(id) ON DELETE CASCADE,
    start_time TIMESTAMPTZ NOT NULL,
    end_time TIMESTAMPTZ,
    duration_seconds INT,
    distance_km DECIMAL(8,2),
    max_speed DECIMAL(8,2) DEFAULT 0,
    avg_speed DECIMAL(8,2) DEFAULT 0,
    rate_per_minute DECIMAL(5,2) NOT NULL DEFAULT 2.00,
    final_cost DECIMAL(10,2),
    start_latitude DECIMAL(10,7),
    start_longitude DECIMAL(10,7),
    end_latitude DECIMAL(10,7),
    end_longitude DECIMAL(10,7),
    route_data JSONB,
    created_at TIMESTAMPTZ DEFAULT NOW()
);

-- ====================================
-- SECTION 5: PAYMENTS TABLE
-- ====================================

CREATE TABLE IF NOT EXISTS payments (
    id UUID PRIMARY KEY DEFAULT uuid_generate_v4(),
    user_id UUID REFERENCES users(id) ON DELETE CASCADE,
    rental_id UUID REFERENCES rentals(id) ON DELETE SET NULL,
    amount DECIMAL(10,2) NOT NULL,
    payment_method VARCHAR(50),
    status VARCHAR(20) DEFAULT 'pending' CHECK (status IN ('pending', 'completed', 'failed')),
    transaction_id VARCHAR(100),
    created_at TIMESTAMPTZ DEFAULT NOW()
);

-- ====================================
-- SECTION 6: WALLET TRANSACTIONS TABLE
-- ====================================

CREATE TABLE IF NOT EXISTS wallet_transactions (
    id UUID PRIMARY KEY DEFAULT uuid_generate_v4(),
    user_id UUID REFERENCES users(id) ON DELETE CASCADE,
    type VARCHAR(10) NOT NULL CHECK (type IN ('credit', 'debit')),
    amount DECIMAL(10,2) NOT NULL,
    balance_after DECIMAL(10,2) NOT NULL,
    description VARCHAR(255),
    created_at TIMESTAMPTZ DEFAULT NOW()
);

-- ====================================
-- SECTION 7: CYCLE HISTORY TABLE
-- ====================================

CREATE TABLE IF NOT EXISTS cycle_history (
    id UUID PRIMARY KEY DEFAULT uuid_generate_v4(),
    cycle_id VARCHAR(50) NOT NULL,
    user_id UUID REFERENCES users(id),
    distance DOUBLE PRECISION DEFAULT 0,
    duration_seconds INTEGER DEFAULT 0,
    max_speed DOUBLE PRECISION DEFAULT 0,
    avg_speed DOUBLE PRECISION DEFAULT 0,
    start_time TIMESTAMPTZ NOT NULL,
    end_time TIMESTAMPTZ NOT NULL,
    route_data JSONB,
    created_at TIMESTAMPTZ DEFAULT NOW(),
    FOREIGN KEY (cycle_id) REFERENCES cycles(cycle_id) ON DELETE CASCADE
);

-- ====================================
-- SECTION 8: INDEXES FOR PERFORMANCE
-- ====================================

CREATE INDEX IF NOT EXISTS idx_users_email ON users(email);
CREATE INDEX IF NOT EXISTS idx_users_rfid ON users(rfid_uid);
CREATE INDEX IF NOT EXISTS idx_cycles_status ON cycles(status);
CREATE INDEX IF NOT EXISTS idx_cycles_cycle_id ON cycles(cycle_id);
CREATE INDEX IF NOT EXISTS idx_cycles_mac_address ON cycles(mac_address);
CREATE INDEX IF NOT EXISTS idx_rentals_user_id ON rentals(user_id);
CREATE INDEX IF NOT EXISTS idx_rentals_cycle_id ON rentals(cycle_id);
CREATE INDEX IF NOT EXISTS idx_rentals_start_time ON rentals(start_time);
CREATE INDEX IF NOT EXISTS idx_payments_user_id ON payments(user_id);
CREATE INDEX IF NOT EXISTS idx_wallet_transactions_user_id ON wallet_transactions(user_id);
CREATE INDEX IF NOT EXISTS idx_history_cycle_id ON cycle_history(cycle_id);
CREATE INDEX IF NOT EXISTS idx_history_user_id ON cycle_history(user_id);

-- ====================================
-- SECTION 9: FUNCTIONS & TRIGGERS
-- ====================================

-- Function to update updated_at timestamp
CREATE OR REPLACE FUNCTION update_updated_at_column()
RETURNS TRIGGER AS $$
BEGIN
    NEW.updated_at = NOW();
    RETURN NEW;
END;
$$ language 'plpgsql';

-- Trigger for users table
DROP TRIGGER IF EXISTS update_users_updated_at ON users;
CREATE TRIGGER update_users_updated_at BEFORE UPDATE ON users
    FOR EACH ROW EXECUTE FUNCTION update_updated_at_column();

-- ====================================
-- SECTION 10: ROW LEVEL SECURITY (RLS)
-- ====================================

ALTER TABLE users ENABLE ROW LEVEL SECURITY;
ALTER TABLE cycles ENABLE ROW LEVEL SECURITY;
ALTER TABLE rentals ENABLE ROW LEVEL SECURITY;
ALTER TABLE payments ENABLE ROW LEVEL SECURITY;
ALTER TABLE wallet_transactions ENABLE ROW LEVEL SECURITY;
ALTER TABLE cycle_history ENABLE ROW LEVEL SECURITY;

-- ====================================
-- SECTION 11: SECURITY POLICIES
-- ====================================

-- Drop existing policies
DROP POLICY IF EXISTS "Users can view own data" ON users;
DROP POLICY IF EXISTS "Users can update own data" ON users;
DROP POLICY IF EXISTS "Anyone can view cycles" ON cycles;
DROP POLICY IF EXISTS "Anyone can update cycles" ON cycles;
DROP POLICY IF EXISTS "Anyone can insert cycles" ON cycles;
DROP POLICY IF EXISTS "Users can view own rentals" ON rentals;
DROP POLICY IF EXISTS "Users can create rentals" ON rentals;
DROP POLICY IF EXISTS "Users can view own payments" ON payments;
DROP POLICY IF EXISTS "Users can view own wallet transactions" ON wallet_transactions;
DROP POLICY IF EXISTS "Enable read access for all users" ON cycles;
DROP POLICY IF EXISTS "Enable insert for all users" ON cycles;
DROP POLICY IF EXISTS "Enable update for all users" ON cycles;
DROP POLICY IF EXISTS "Enable delete for all users" ON cycles;
DROP POLICY IF EXISTS "Enable read access for all users" ON users;
DROP POLICY IF EXISTS "Enable insert for all users" ON users;
DROP POLICY IF EXISTS "Enable read access for all users" ON cycle_history;
DROP POLICY IF EXISTS "Enable insert for all users" ON cycle_history;

-- Users policies
CREATE POLICY "Users can view own data" ON users
    FOR SELECT USING (auth.uid()::text = id::text);

CREATE POLICY "Users can update own data" ON users
    FOR UPDATE USING (auth.uid()::text = id::text);

-- Cycles policies (Admin/Public)
CREATE POLICY "Anyone can read cycles" ON cycles
    FOR SELECT USING (true);

CREATE POLICY "Anyone can update cycles" ON cycles
    FOR UPDATE USING (true);

CREATE POLICY "Anyone can insert cycles" ON cycles
    FOR INSERT WITH CHECK (true);

-- Rentals policies
CREATE POLICY "Users can view own rentals" ON rentals
    FOR SELECT USING (auth.uid()::text = user_id::text);

CREATE POLICY "Users can create rentals" ON rentals
    FOR INSERT WITH CHECK (auth.uid()::text = user_id::text);

-- Payments policies
CREATE POLICY "Users can view own payments" ON payments
    FOR SELECT USING (auth.uid()::text = user_id::text);

-- Wallet transaction policies
CREATE POLICY "Users can view own wallet transactions" ON wallet_transactions
    FOR SELECT USING (auth.uid()::text = user_id::text);

-- Cycle history policies
CREATE POLICY "Anyone can read cycle history" ON cycle_history
    FOR SELECT USING (true);

CREATE POLICY "Anyone can insert cycle history" ON cycle_history
    FOR INSERT WITH CHECK (true);

-- ====================================
-- SECTION 12: SAMPLE DATA (Testing)
-- ====================================

-- Insert sample cycles
INSERT INTO cycles (cycle_id, esp32_id, mac_address, status, battery_percent, latitude, longitude, last_seen)
VALUES 
    ('CYCLE_001', 'ESP32_001', 'AA:BB:CC:DD:EE:01', 'available', 85, 13.0827, 80.2707, NOW()),
    ('CYCLE_002', 'ESP32_002', 'AA:BB:CC:DD:EE:02', 'available', 92, 13.0850, 80.2750, NOW()),
    ('CYCLE_003', 'ESP32_003', 'AA:BB:CC:DD:EE:03', 'in_use', 45, 13.0800, 80.2680, NOW())
ON CONFLICT (cycle_id) DO NOTHING;

-- Sample user (optional - uncomment to use)
-- INSERT INTO users (name, email, phone, balance) VALUES
--     ('Test User', 'test@example.com', '+1234567890', 100.00)
-- ON CONFLICT (email) DO NOTHING;

-- ====================================
-- END OF DATABASE SETUP
-- ====================================
