# ESP32 Rack Fan Controller

## 🎯 Projekt-Übersicht

Automatische Lüftersteuerung basierend auf Temperaturmessungen mit MQTT-Integration für Home Assistant.

## ✨ Features

### Kernfunktionen
- **Automatische Lüftersteuerung**: Linear zwischen Min/Max Temperatur, auf 1% gerundet; Änderungsintervall einstellbar
- **Manuelle Übersteuerung**: Direktsteuerung des Lüfters über Web Interface
- **MQTT Integration**: Automatisches Publishing von Temperaturen und Lüftergeschwindigkeit
- **Persistente Konfiguration**: WLAN-, MQTT- und Regelungseinstellungen überleben einen Neustart

### Hardware
- **Bis zu 5 DS18B20** Temperatursensoren (OneWire auf GPIO 4, standardmäßig 2 aktiv)
- **2x Noctua NF-F12 industrialPPC-2000 PWM** Lüfter
  - Fan 1: PWM auf GPIO 5, Tacho auf GPIO 32
  - Fan 2: PWM auf GPIO 18, Tacho auf GPIO 33
  - Beide Lüfter werden parallel mit gleicher Geschwindigkeit gesteuert
- **ESP32 DevKit V1**

### MQTT Topics
- `esp/rack/temperature1` - Sensor 1
- `esp/rack/temperature2` - Sensor 2  
- `esp/rack/temperature3` bis `esp/rack/temperature5` - weitere aktive Sensoren
- `esp/rack/fan/speed` - Aktuelle Lüftergeschwindigkeit (0-100%)

### MQTT Update-Logik
- **Regulär**: Alle 60 Sekunden
- **Bei Änderung**: Temperaturabweichung > 1% oder PWM-Änderung um mindestens einen Prozentpunkt (mindestens 5 Sekunden Abstand)
- **Sensorausfall**: Ungültige Messwerte werden nicht veröffentlicht. Der letzte `retained` MQTT-Wert bleibt deshalb beim Broker erhalten.

### Fan Control Logik
- **Sensor-Auswahl**: Maximum aller verfügbaren Sensoren
- **Linear**: Zwischen Min-Temp (0%) und Max-Temp (100%)
- **Auflösung**: Auf ganze Prozent gerundet. Positive Werte unter der eingestellten Mindestgeschwindigkeit werden auf diese angehoben.
- **Zeitverhalten**: Die Temperatur wird ungefähr alle 2 Sekunden gelesen. Der PWM-Sollwert wird regulär frühestens nach dem einstellbaren Intervall geändert (2–3600 Sekunden, standardmäßig 60), und zwar direkt auf den dann berechneten Wert. Das ist keine Begrenzung auf 1 Prozentpunkt pro Intervall.
- **Ausnahmen**: Bei mindestens Max-Temperatur werden sofort 100% angefordert. Die erste gültige Messung und die Wiederkehr eines gültigen Sensors nach einem vollständigen Sensorausfall werden sofort verarbeitet. Im manuellen Modus gelten keine Wartezeiten.
- **Sensorausfall**: Ohne gültige Temperatur schaltet der Automatikmodus die Lüfter sofort aus. Als gültig gelten Messwerte von 0 bis 80°C.
- **Default**: 25°C = 0%, 40°C = 100%, Mindestgeschwindigkeit 15%, Änderungsintervall 60 Sekunden.

## 🚀 Quick Start

### 1. Hardware aufbauen
```
DS18B20 Sensoren:     GPIO 4 (OneWire)

Fan 1 (NF-F12):
  - PWM Signal:       GPIO 5
  - Tacho Signal:     GPIO 32
  - +12V, GND:        Netzteil

Fan 2 (NF-F12):
  - PWM Signal:       GPIO 18
  - Tacho Signal:     GPIO 33
  - +12V, GND:        Netzteil

ESP32:
  - 3.3V, GND:        Für Sensoren
```

**Hinweis**: Die Noctua NF-F12 industrialPPC-2000 PWM benötigen 12V Spannungsversorgung. 
Die PWM-Signale (25kHz) von den ESP32 GPIOs steuern beide Lüfter parallel.

### 2. Projekt bauen und hochladen
```bash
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

### WiFi
Bis zu fünf Netzwerke können im Webinterface verwaltet werden. Beim Start versucht der ESP32 die gespeicherten Netzwerke nacheinander, in bis zu drei Durchläufen. Falls keine Verbindung zustande kommt, startet er den Setup-Hotspot aus `include/config.h`. Ein dort konfiguriertes Standardnetz wird verwendet, wenn keine gespeicherten Netze vorhanden sind. Änderungen an der WLAN-Liste erfordern einen Neustart, um eine neue Verbindung herzustellen.

### MQTT (über Web Interface anpassbar)
- **Broker**: 192.168.1.15 (default)
- **Port**: 1883 (default)
- **Topic Prefix**: esp/rack (default)
- **Auth**: Optional (Username/Password)

### Fan Control (über Web Interface anpassbar)
- **Min Temperatur**: 25.0°C (default) → 0% Speed
- **Max Temperatur**: 40.0°C (default) → 100% Speed
- **Minimale Lüftergeschwindigkeit**: 15% (default)
- **Aktive Sensoren**: 2 (default; 1–5 einstellbar)
- **Mindestzeit zwischen automatischen Änderungen**: 60 Sekunden (default; 2–3600 Sekunden einstellbar)

Gespeicherte Einstellungen haben Vorrang vor den Standardwerten in `include/config.h`.

## 📊 Web Interface

### Hauptseite
- **Live Temperaturanzeige**: Je eine Anzeige pro aktivem Sensor
- **Fan Control**: Auto/Manual Toggle, PWM-Sollwert und Drehzahlanzeige für beide Lüfter
- **Manuelle Steuerung**: Slider + Preset-Buttons (0%, 25%, 50%, 75%, 100%)

### Konfiguration
- **Auto Control Settings**: Sensoranzahl, Min/Max Temperatur, Mindestgeschwindigkeit und Änderungsintervall einstellen
- **MQTT Configuration**: Broker, Port, Topics, Authentication
- **WiFi Networks**: Netzwerke scannen, hinzufügen und löschen
- **System Info**: IP, Uptime, Restart-Button

## 🔧 Technische Details

### Libraries
- ESPAsyncWebServer - Async Web Server
- PubSubClient - MQTT Client
- DallasTemperature - DS18B20 Sensoren
- ArduinoJson - JSON Serialisierung
- Preferences - Persistente Speicherung

### Persistente Speicherung
Folgende Einstellungen werden im ESP32 Flash gespeichert:
- MQTT Broker, Port, User, Password, Topic Prefix
- Fan Min/Max Temperatur, Mindestgeschwindigkeit, Änderungsintervall und aktive Sensoranzahl
- Bis zu fünf WLAN-Netzwerke

Der manuelle Modus und sein Sollwert werden nicht dauerhaft gespeichert.

### API Endpoints

#### GET `/api/data`
Liefert aktuellen Status:
```json
{
  "temp1": 17.5,
  "temp2": 18.2,
  "temp3": -999.0,
  "fanSpeed": 35,
  "fan1RPM": 700,
  "fan2RPM": 700,
  "activeSensorCount": 2,
  "fanAutoIntervalSeconds": 60,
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
  "mqttBroker": "192.168.1.15",
  "mqttPort": 1883,
  "mqttTopicPrefix": "esp/rack",
  "fanMinTemp": 25.0,
  "fanMaxTemp": 40.0,
  "fanMinSpeed": 15,
  "fanAutoIntervalSeconds": 60,
  "activeSensorCount": 2
}
```

#### POST `/api/restart`
Startet ESP32 neu

#### WLAN-Endpunkte
- GET `/api/wifi/list`: gespeicherte Netzwerke und Verbindungsstatus
- GET `/api/wifi/scan`: verfügbare Netzwerke scannen
- POST `/api/wifi/add`: Netzwerk mit `ssid` und `password` hinzufügen oder aktualisieren
- POST `/api/wifi/delete`: Netzwerk anhand der `ssid` löschen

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
MQTT Broker: 192.168.1.15:1883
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
