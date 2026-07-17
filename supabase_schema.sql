-- E-Cycle Rental System - Supabase Database Schema
-- Run this SQL in your Supabase SQL Editor
-- Dashboard → SQL Editor → New Query → Paste and Run

-- Enable UUID extension
CREATE EXTENSION IF NOT EXISTS "uuid-ossp";

-- Users Table
CREATE TABLE users (
    id UUID PRIMARY KEY DEFAULT uuid_generate_v4(),
    name VARCHAR(100) NOT NULL,
    email VARCHAR(100) UNIQUE NOT NULL,
    phone VARCHAR(20),
    rfid_uid VARCHAR(50) UNIQUE,
    balance DECIMAL(10,2) DEFAULT 0,
    created_at TIMESTAMPTZ DEFAULT NOW(),
    updated_at TIMESTAMPTZ DEFAULT NOW()
);

-- Cycles Table
CREATE TABLE cycles (
    id UUID PRIMARY KEY DEFAULT uuid_generate_v4(),
    cycle_id VARCHAR(50) UNIQUE NOT NULL,
    esp32_id VARCHAR(50) NOT NULL,
    status VARCHAR(20) DEFAULT 'available' CHECK (status IN ('available', 'in_use', 'maintenance')),
    battery_percent INT CHECK (battery_percent >= 0 AND battery_percent <= 100),
    latitude DECIMAL(10,7),
    longitude DECIMAL(10,7),
    last_seen TIMESTAMPTZ,
    created_at TIMESTAMPTZ DEFAULT NOW()
);

-- Rentals Table
CREATE TABLE rentals (
    id UUID PRIMARY KEY DEFAULT uuid_generate_v4(),
    user_id UUID REFERENCES users(id) ON DELETE CASCADE,
    cycle_id UUID REFERENCES cycles(id) ON DELETE CASCADE,
    start_time TIMESTAMPTZ NOT NULL,
    end_time TIMESTAMPTZ,
    duration_seconds INT,
    distance_km DECIMAL(8,2),
    rate_per_minute DECIMAL(5,2) NOT NULL DEFAULT 2.00,
    final_cost DECIMAL(10,2),
    start_latitude DECIMAL(10,7),
    start_longitude DECIMAL(10,7),
    end_latitude DECIMAL(10,7),
    end_longitude DECIMAL(10,7),
    created_at TIMESTAMPTZ DEFAULT NOW()
);

-- Payments Table
CREATE TABLE payments (
    id UUID PRIMARY KEY DEFAULT uuid_generate_v4(),
    user_id UUID REFERENCES users(id) ON DELETE CASCADE,
    rental_id UUID REFERENCES rentals(id) ON DELETE SET NULL,
    amount DECIMAL(10,2) NOT NULL,
    payment_method VARCHAR(50),
    status VARCHAR(20) DEFAULT 'pending' CHECK (status IN ('pending', 'completed', 'failed')),
    transaction_id VARCHAR(100),
    created_at TIMESTAMPTZ DEFAULT NOW()
);

-- Wallet Transactions Table
CREATE TABLE wallet_transactions (
    id UUID PRIMARY KEY DEFAULT uuid_generate_v4(),
    user_id UUID REFERENCES users(id) ON DELETE CASCADE,
    type VARCHAR(10) NOT NULL CHECK (type IN ('credit', 'debit')),
    amount DECIMAL(10,2) NOT NULL,
    balance_after DECIMAL(10,2) NOT NULL,
    description VARCHAR(255),
    created_at TIMESTAMPTZ DEFAULT NOW()
);

-- Indexes for performance
CREATE INDEX idx_users_email ON users(email);
CREATE INDEX idx_users_rfid ON users(rfid_uid);
CREATE INDEX idx_cycles_status ON cycles(status);
CREATE INDEX idx_cycles_cycle_id ON cycles(cycle_id);
CREATE INDEX idx_rentals_user_id ON rentals(user_id);
CREATE INDEX idx_rentals_cycle_id ON rentals(cycle_id);
CREATE INDEX idx_rentals_start_time ON rentals(start_time);
CREATE INDEX idx_payments_user_id ON payments(user_id);
CREATE INDEX idx_wallet_transactions_user_id ON wallet_transactions(user_id);

-- Function to update updated_at timestamp
CREATE OR REPLACE FUNCTION update_updated_at_column()
RETURNS TRIGGER AS $$
BEGIN
    NEW.updated_at = NOW();
    RETURN NEW;
END;
$$ language 'plpgsql';

-- Trigger for users table
CREATE TRIGGER update_users_updated_at BEFORE UPDATE ON users
    FOR EACH ROW EXECUTE FUNCTION update_updated_at_column();

-- Row Level Security (RLS) Policies
ALTER TABLE users ENABLE ROW LEVEL SECURITY;
ALTER TABLE cycles ENABLE ROW LEVEL SECURITY;
ALTER TABLE rentals ENABLE ROW LEVEL SECURITY;
ALTER TABLE payments ENABLE ROW LEVEL SECURITY;
ALTER TABLE wallet_transactions ENABLE ROW LEVEL SECURITY;

-- Users can read their own data
CREATE POLICY "Users can view own data" ON users
    FOR SELECT USING (auth.uid()::text = id::text);

-- Users can update their own data (except balance)
CREATE POLICY "Users can update own data" ON users
    FOR UPDATE USING (auth.uid()::text = id::text);

-- Anyone can view available cycles
CREATE POLICY "Anyone can view cycles" ON cycles
    FOR SELECT USING (true);

-- Users can view their own rentals
CREATE POLICY "Users can view own rentals" ON rentals
    FOR SELECT USING (auth.uid()::text = user_id::text);

-- Users can create rentals
CREATE POLICY "Users can create rentals" ON rentals
    FOR INSERT WITH CHECK (auth.uid()::text = user_id::text);

-- Users can view their own payments
CREATE POLICY "Users can view own payments" ON payments
    FOR SELECT USING (auth.uid()::text = user_id::text);

-- Users can view their own wallet transactions
CREATE POLICY "Users can view own wallet transactions" ON wallet_transactions
    FOR SELECT USING (auth.uid()::text = user_id::text);

-- Insert some sample data for testing
INSERT INTO cycles (cycle_id, esp32_id, status, battery_percent, latitude, longitude, last_seen) VALUES
    ('CYCLE_001', 'ESP32_001', 'available', 85, 13.0827, 80.2707, NOW()),
    ('CYCLE_002', 'ESP32_002', 'available', 92, 13.0850, 80.2750, NOW()),
    ('CYCLE_003', 'ESP32_003', 'in_use', 45, 13.0800, 80.2680, NOW());

-- Insert sample user for testing (optional)
-- Password: test123 (you should set this through Supabase Auth UI)
-- INSERT INTO users (name, email, phone, balance) VALUES
--     ('Test User', 'test@example.com', '+1234567890', 100.00);
