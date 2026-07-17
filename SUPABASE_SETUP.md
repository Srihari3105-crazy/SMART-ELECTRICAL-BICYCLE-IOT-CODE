# Supabase Database Setup for E-Cycle Government Tracking System

## Overview
This system tracks e-cycles sold to customers for government monitoring. No rental functionality - each user owns their e-cycle, and the government can track all registered vehicles.

## Database Schema

### 1. Users Table
Stores customer/owner information.

```sql
CREATE TABLE users (
  id UUID PRIMARY KEY DEFAULT uuid_generate_v4(),
  email TEXT UNIQUE NOT NULL,
  name TEXT,
  phone TEXT,
  cycle_id TEXT REFERENCES cycles(cycle_id),
  role TEXT DEFAULT 'user', -- 'user' or 'admin'
  created_at TIMESTAMP WITH TIME ZONE DEFAULT NOW()
);

-- Enable Row Level Security
ALTER TABLE users ENABLE ROW LEVEL SECURITY;

-- Policy: Users can read their own data
CREATE POLICY "Users can read own data"
  ON users FOR SELECT
  USING (auth.uid()::text = id);

-- Policy: Admins can read all users
CREATE POLICY "Admins can read all users"
  ON users FOR SELECT
  USING (
    EXISTS (
      SELECT 1 FROM users 
      WHERE id = auth.uid()::text 
      AND role = 'admin'
    )
  );
```

### 2. Cycles Table
Stores all registered e-cycles in the system.

```sql
CREATE TABLE cycles (
  id UUID PRIMARY KEY DEFAULT uuid_generate_v4(),
  cycle_id TEXT UNIQUE NOT NULL, -- Physical cycle ID (printed on vehicle)
  esp32_ip TEXT NOT NULL,
  user_id UUID REFERENCES users(id), -- Owner of this cycle
  battery_percent INTEGER DEFAULT 0,
  latitude DOUBLE PRECISION DEFAULT 0,
  longitude DOUBLE PRECISION DEFAULT 0,
  speed DOUBLE PRECISION DEFAULT 0,
  is_riding BOOLEAN DEFAULT FALSE,
  is_charging BOOLEAN DEFAULT FALSE,
  relay_enabled BOOLEAN DEFAULT TRUE,
  temperature INTEGER DEFAULT 0,
  last_seen TIMESTAMP WITH TIME ZONE DEFAULT NOW(),
  created_at TIMESTAMP WITH TIME ZONE DEFAULT NOW()
);

-- Enable Row Level Security
ALTER TABLE cycles ENABLE ROW LEVEL SECURITY;

-- Policy: Users can read their own cycle
CREATE POLICY "Users can read own cycle"
  ON cycles FOR SELECT
  USING (user_id::text = auth.uid()::text);

-- Policy: Users can update their own cycle status
CREATE POLICY "Users can update own cycle"
  ON cycles FOR UPDATE
  USING (user_id::text = auth.uid()::text);

-- Policy: Admins can read all cycles
CREATE POLICY "Admins can read all cycles"
  ON cycles FOR SELECT
  USING (
    EXISTS (
      SELECT 1 FROM users 
      WHERE id = auth.uid()::text 
      AND role = 'admin'
    )
  );

-- Policy: Admins can insert/update/delete cycles
CREATE POLICY "Admins can manage cycles"
  ON cycles FOR ALL
  USING (
    EXISTS (
      SELECT 1 FROM users 
      WHERE id = auth.uid()::text 
      AND role = 'admin'
    )
  );

-- Index for faster queries
CREATE INDEX idx_cycles_user_id ON cycles(user_id);
CREATE INDEX idx_cycles_cycle_id ON cycles(cycle_id);
```

### 3. Cycle History Table (Optional - for ride tracking)
Stores historical ride data for analysis.

```sql
CREATE TABLE cycle_history (
  id UUID PRIMARY KEY DEFAULT uuid_generate_v4(),
  cycle_id TEXT NOT NULL REFERENCES cycles(cycle_id),
  user_id UUID REFERENCES users(id),
  distance DOUBLE PRECISION DEFAULT 0,
  duration_seconds INTEGER DEFAULT 0,
  max_speed DOUBLE PRECISION DEFAULT 0,
  avg_speed DOUBLE PRECISION DEFAULT 0,
  start_time TIMESTAMP WITH TIME ZONE NOT NULL,
  end_time TIMESTAMP WITH TIME ZONE NOT NULL,
  route_data JSONB, -- GPS coordinates along the route
  created_at TIMESTAMP WITH TIME ZONE DEFAULT NOW()
);

-- Enable Row Level Security
ALTER TABLE cycle_history ENABLE ROW LEVEL SECURITY;

-- Policy: Users can read their own history
CREATE POLICY "Users can read own history"
  ON cycle_history FOR SELECT
  USING (user_id::text = auth.uid()::text);

-- Policy: Admins can read all history
CREATE POLICY "Admins can read all history"
  ON cycle_history FOR SELECT
  USING (
    EXISTS (
      SELECT 1 FROM users 
      WHERE id = auth.uid()::text 
      AND role = 'admin'
    )
  );

-- Index for faster queries
CREATE INDEX idx_history_cycle_id ON cycle_history(cycle_id);
CREATE INDEX idx_history_user_id ON cycle_history(user_id);
CREATE INDEX idx_history_start_time ON cycle_history(start_time DESC);
```

## Setup Instructions

1. **Create Supabase Project**
   - Go to https://app.supabase.com
   - Create a new project
   - Wait for database to initialize

2. **Run SQL Scripts**
   - Go to SQL Editor in Supabase dashboard
   - Copy and paste each table creation script above
   - Execute them in order (users → cycles → cycle_history)

3. **Create Admin User**
   ```sql
   -- After signing up a user through the app, make them admin:
   UPDATE users 
   SET role = 'admin' 
   WHERE email = 'your-admin@email.com';
   ```

4. **Update App Configuration**
   - Copy your Supabase URL and Anon Key from Project Settings → API
   - Update `src/services/supabaseClient.ts`:
   ```typescript
   const SUPABASE_URL = 'https://your-project.supabase.co';
   const SUPABASE_ANON_KEY = 'your-anon-key-here';
   ```

5. **Test Authentication**
   - Run the app: `npx expo start`
   - Sign up a new user
   - Verify user appears in Supabase Authentication tab

## Data Flow

1. **User Side:**
   - User signs in with email/password
   - User sees their registered e-cycle status
   - Real-time data from ESP32 updates cycle status in Supabase
   - User can view their ride history

2. **Admin Side:**
   - Admin signs in and accesses Government Dashboard
   - Admin sees all registered e-cycles in the system
   - Real-time monitoring of battery, location, speed, temperature
   - Can unassign cycles from users if needed

3. **ESP32 Integration:**
   - ESP32 sends data to React Native app via WiFi
   - App updates Supabase with latest cycle telemetry
   - Government dashboard shows real-time data for all cycles

## Security Notes

- Row Level Security (RLS) ensures users can only see their own cycle
- Admins have read access to all cycles for government tracking
- Authentication handled by Supabase Auth
- ESP32 IP addresses stored for direct communication
- No sensitive payment or rental data (this is not a rental system)
