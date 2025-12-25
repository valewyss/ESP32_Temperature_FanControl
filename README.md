# ESP32 Rack Fan Controller - Simple_2

## 🎯 Projekt-Übersicht

Automatische Lüftersteuerung basierend auf Temperaturmessungen mit MQTT-Integration für Home Assistant.

## ✨ Features

### Kernfunktionen
- **Automatische Lüftersteuerung**: Linear gesteuert zwischen Min/Max Temperatur (0-100% in 5% Schritten)
- **Manuelle Übersteuerung**: Direktsteuerung des Lüfters über Web Interface
- **MQTT Integration**: Automatisches Publishing von Temperaturen und Lüftergeschwindigkeit
- **Persistente Konfiguration**: Alle Einstellungen überleben Neustart

### Hardware
- **3x DS18B20** Temperatursensoren (OneWire auf GPIO 4)
- **2x Noctua NF-F12 industrialPPC-2000 PWM** Lüfter
  - Fan 1: PWM auf GPIO 5, Tacho auf GPIO 18
  - Fan 2: PWM auf GPIO 19, Tacho auf GPIO 21
  - Beide Lüfter werden parallel mit gleicher Geschwindigkeit gesteuert
- **ESP32 DevKit V1**

### MQTT Topics
- `esp/rack/temperature1` - Sensor 1
- `esp/rack/temperature2` - Sensor 2  
- `esp/rack/temperature3` - Sensor 3
- `esp/rack/fan/speed` - Aktuelle Lüftergeschwindigkeit (0-100%)

### MQTT Update-Logik
- **Regulär**: Alle 60 Sekunden
- **Bei Änderung**: > 1% Abweichung (mindestens 5 Sekunden Abstand)

### Fan Control Logik
- **Sensor-Auswahl**: Maximum aller verfügbaren Sensoren
- **Linear**: Zwischen Min-Temp (0%) und Max-Temp (100%)
- **Schritte**: 5% (0%, 5%, 10%, ..., 100%)
- **Default**: 25°C = 0%, 40°C = 100%

## 🚀 Quick Start

### 1. Hardware aufbauen
```
DS18B20 Sensoren:     GPIO 4 (OneWire)

Fan 1 (NF-F12):
  - PWM Signal:       GPIO 5
  - Tacho Signal:     GPIO 18
  - +12V, GND:        Netzteil

Fan 2 (NF-F12):
  - PWM Signal:       GPIO 19
  - Tacho Signal:     GPIO 21
  - +12V, GND:        Netzteil

ESP32:
  - 3.3V, GND:        Für Sensoren
```

**Hinweis**: Die Noctua NF-F12 industrialPPC-2000 PWM benötigen 12V Spannungsversorgung. 
Die PWM-Signale (25kHz) von den ESP32 GPIOs steuern beide Lüfter parallel.

### 2. Projekt bauen und hochladen
```bash
cd Simple_2
platformio run --target upload        # Firmware
platformio run --target uploadfs      # Web Interface
```

### 3. Serial Monitor öffnen
```bash
platformio device monitor
```

### 4. Web Interface öffnen
Nach erfolgreichem WiFi-Connect:
```
http://<ESP32-IP-Address>
```

## ⚙️ Konfiguration

### WiFi (hardcoded)
In `include/config.h`:
```cpp
#define WIFI_SSID "WLAN-NAME"
#define WIFI_PASSWORD "wlan-password"
```

### MQTT (über Web Interface anpassbar)
- **Broker**: 192.168.1.12 (default)
- **Port**: 1883 (default)
- **Topic Prefix**: esp/rack (default)
- **Auth**: Optional (Username/Password)

### Fan Control (über Web Interface anpassbar)
- **Min Temperatur**: 25.0°C (default) → 0% Speed
- **Max Temperatur**: 40.0°C (default) → 100% Speed

## 📊 Web Interface

### Hauptseite
- **Live Temperaturanzeige**: Alle 3 Sensoren
- **Fan Control**: Auto/Manual Toggle + Speed Display
- **Manuelle Steuerung**: Slider + Preset-Buttons (0%, 25%, 50%, 75%, 100%)

### Konfiguration
- **Auto Control Settings**: Min/Max Temperatur einstellen
- **MQTT Configuration**: Broker, Port, Topics, Authentication
- **System Info**: IP, Uptime, Restart-Button

## 🔧 Technische Details

### Libraries
- ESPAsyncWebServer - Async Web Server
- PubSubClient - MQTT Client
- DallasTemperature - DS18B20 Sensoren
- ArduinoJson - JSON Serialisierung
- Preferences - Persistente Speicherung

### Persistente Speicherung
Alle Einstellungen werden im ESP32 Flash gespeichert:
- MQTT Broker, Port, User, Password, Topic Prefix
- Fan Min/Max Temperatur

### API Endpoints

#### GET `/api/data`
Liefert aktuellen Status:
```json
{
  "temp1": 17.5,
  "temp2": 18.2,
  "temp3": -999.0,
  "fanSpeed": 35,
  "manualMode": false,
  "mqttConnected": true,
  "fanMinTemp": 25.0,
  "fanMaxTemp": 40.0,
  ...
}
```

#### POST `/api/fan`
Setzt manuellen Modus:
```json
{
  "manual": true,
  "speed": 75
}
```

#### POST `/api/config`
Speichert Konfiguration:
```json
{
  "mqttBroker": "192.168.1.12",
  "mqttPort": 1883,
  "mqttTopicPrefix": "esp/rack",
  "fanMinTemp": 25.0,
  "fanMaxTemp": 40.0
}
```

#### POST `/api/restart`
Startet ESP32 neu

## 📡 Home Assistant Integration

### MQTT Sensors Configuration

Füge folgendes zu deiner `configuration.yaml` oder einem separaten Sensor-File hinzu:

```yaml
# ESP32 Rack Fan Controller - MQTT Sensors
mqtt:
  sensor:
    # Temperatur Sensor 1
    - name: "Rack Temperature 1"
      state_topic: "esp/rack/temperature1"
      unit_of_measurement: "°C"
      device_class: temperature
      state_class: measurement
      icon: mdi:thermometer
      
    # Temperatur Sensor 2
    - name: "Rack Temperature 2"
      state_topic: "esp/rack/temperature2"
      unit_of_measurement: "°C"
      device_class: temperature
      state_class: measurement
      icon: mdi:thermometer
      
    # Temperatur Sensor 3
    - name: "Rack Temperature 3"
      state_topic: "esp/rack/temperature3"
      unit_of_measurement: "°C"
      device_class: temperature
      state_class: measurement
      icon: mdi:thermometer
      
    # Fan Speed
    - name: "Rack Fan Speed"
      state_topic: "esp/rack/fan/speed"
      unit_of_measurement: "%"
      icon: mdi:fan
      state_class: measurement
```

**Hinweis:** Passe `esp/rack` an dein konfiguriertes Topic-Prefix an, falls du es im Web-Interface geändert hast.

### Beispiel Dashboard Card

```yaml
type: entities
title: Rack Monitoring
entities:
  - entity: sensor.rack_temperature_1
    name: Sensor 1
  - entity: sensor.rack_temperature_2
    name: Sensor 2
  - entity: sensor.rack_temperature_3
    name: Sensor 3
  - entity: sensor.rack_fan_speed
    name: Fan Speed
```

## 🐛 Debugging

### Serial Output
```
=== ESP32 Rack Fan Controller ===
MQTT Broker: 192.168.1.12:1883
MQTT Topic Prefix: esp/rack
Fan Control: 25.0°C - 40.0°C
Found 2 temperature sensors
Web server started on http://192.168.1.99
Temps: 17.5°C, 18.2°C, N/A | Fan: 35% | Mode: AUTO
```

### Common Issues
1. **MQTT nicht verbunden**: Broker-IP prüfen
2. **Sensor zeigt N/A**: Verkabelung prüfen (OneWire auf GPIO 4)
3. **Fan läuft nicht**: PWM-Pin prüfen (GPIO 5)

## 📝 Änderungshistorie

### v1.0.0 (2024-12-23)
- ✅ Initiale Version
- ✅ Automatische Fan-Steuerung basierend auf Max-Temperatur
- ✅ MQTT Integration mit konfigurierbaren Topics
- ✅ Persistente Konfiguration
- ✅ Web Interface mit Live-Updates
- ✅ Manuelle Übersteuerung

## 📄 Lizenz

Dieses Projekt ist Open Source.
