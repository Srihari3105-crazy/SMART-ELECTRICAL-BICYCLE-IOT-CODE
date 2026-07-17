import React, { useState, useEffect } from 'react';
import { NavigationContainer } from '@react-navigation/native';
import { createBottomTabNavigator } from '@react-navigation/bottom-tabs';
import { createStackNavigator } from '@react-navigation/stack';
import { StatusBar } from 'expo-status-bar';
import { SafeAreaProvider } from 'react-native-safe-area-context';
import { Text } from 'react-native';

import LoginScreen from './src/screens/LoginScreen';
import HomeScreen from './src/screens/HomeScreen';
import GeoFencingScreen from './src/screens/GeoFencingScreen';
import ChargingMonitorScreen from './src/screens/ChargingMonitorScreen';
import RideHistoryScreen from './src/screens/RideHistoryScreen';
import authService from './src/services/authService';
import { Colors } from './src/constants/theme';

const Tab = createBottomTabNavigator();
const Stack = createStackNavigator();

function MainTabs() {
  return (
    <Tab.Navigator
      screenOptions={{
        headerShown: false,
        tabBarStyle: {
          backgroundColor: Colors.backgroundCard,
          borderTopColor: Colors.border,
          borderTopWidth: 1,
          paddingBottom: 8,
          paddingTop: 8,
          height: 65,
        },
        tabBarActiveTintColor: Colors.primary,
        tabBarInactiveTintColor: Colors.textMuted,
        tabBarLabelStyle: {
          fontSize: 10,
          fontWeight: '600',
        },
      }}
    >
      <Tab.Screen
        name="Home"
        component={HomeScreen}
        options={{
          tabBarIcon: ({ color, size }) => <TabIcon emoji="🏠" />,
        }}
      />
      <Tab.Screen
        name="Security"
        component={GeoFencingScreen}
        options={{
          tabBarIcon: ({ color, size }) => <TabIcon emoji="🔒" />,
        }}
      />
      <Tab.Screen
        name="Charging"
        component={ChargingMonitorScreen}
        options={{
          tabBarIcon: ({ color, size }) => <TabIcon emoji="⚡" />,
        }}
      />
      <Tab.Screen
        name="Rides"
        component={RideHistoryScreen}
        options={{
          tabBarIcon: ({ color, size }) => <TabIcon emoji="🗺️" />,
        }}
      />
    </Tab.Navigator>
  );
}

export default function App() {
  const [isAuthenticated, setIsAuthenticated] = useState(false);
  const [loading, setLoading] = useState(true);

  useEffect(() => {
    checkAuth();
  }, []);

  const checkAuth = async () => {
    const session = await authService.getSession();
    setIsAuthenticated(!!session);
    setLoading(false);
  };

  if (loading) {
    return null; // Or a loading screen
  }

  return (
    <SafeAreaProvider>
      <NavigationContainer>
        <StatusBar style="light" />
        {!isAuthenticated ? (
          <LoginScreen onLoginSuccess={() => setIsAuthenticated(true)} />
        ) : (
          <MainTabs />
        )}
      </NavigationContainer>
    </SafeAreaProvider>
  );
}

const TabIcon = ({ emoji }: { emoji: string }) => (
  <Text style={{ fontSize: 24 }}>{emoji}</Text>
);
