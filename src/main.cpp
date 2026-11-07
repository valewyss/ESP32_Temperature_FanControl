#include <Arduino.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <PubSubClient.h>
#include <Preferences.h>
#include "config.h"
#include "fan_control.h"

// Temperature sensors
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);

// Web server
AsyncWebServer server(HTTP_PORT);

// MQTT Client
WiFiClient espClient;
PubSubClient mqttClient(espClient);

// Persistent storage
Preferences preferences;

// WiFi credentials structure
struct WiFiCredentials {
    String ssid;
    String password;
};

// Global variables
float temperatures[MAX_SENSORS] = {-999.0, -999.0, -999.0, -999.0, -999.0};
int fanSpeed = 0;           // Target fan speed (PWM %)
int fan1RPM = 0;            // Fan 1 actual speed (RPM)
int fan2RPM = 0;            // Fan 2 actual speed (RPM)
bool manualMode = false;
int manualFanSpeed = 0;
AutomaticFanControl automaticFanControl;
bool isHotspotMode = false;  // Track if in hotspot mode
int activeSensorCount = DEFAULT_SENSOR_COUNT;  // Number of active sensors (1-5)

// RPM measurement variables
volatile unsigned long fan1PulseCount = 0;
volatile unsigned long fan2PulseCount = 0;
unsigned long lastRpmRead = 0;

// WiFi Networks (up to 5)
WiFiCredentials wifiNetworks[MAX_WIFI_NETWORKS];
int wifiNetworkCount = 0;

// Configuration (loaded from preferences)
String mqttBroker;
int mqttPort;
String mqttUser;
String mqttPassword;
String mqttTopicPrefix;
float fanMinTemp;
float fanMaxTemp;
int fanMinSpeed;        // Minimum fan speed % (15% for Noctua fans)
int fanAutoIntervalSeconds;
bool mqttEnabled;       // Enable/disable MQTT

// Last MQTT values for change detection
float lastMqttTemps[MAX_SENSORS] = {-999.0, -999.0, -999.0, -999.0, -999.0};
int lastMqttFanSpeed = -1;
int lastMqttFan1RPM = -1;
int lastMqttFan2RPM = -1;

// Timing
unsigned long lastTempRead = 0;
unsigned long lastMqttUpdate = 0;
unsigned long lastMqttAttempt = 0;

// Function declarations
void loadConfiguration();
void saveConfiguration();
void setupWiFi();
void setupMQTT();
void reconnectMQTT();
void setupFan();
void setFanSpeed(int speed);
void readTemperatures();
void calculateFanSpeed();
void publishToMQTT();
void setupWebServer();
void setupFileSystem();
String readFile(const char* path);

// ==================== Configuration Management ====================

void loadConfiguration() {
    preferences.begin(PREFS_NAMESPACE, false);
    
    // MQTT Configuration
    mqttBroker = preferences.getString("mqtt_broker", DEFAULT_MQTT_BROKER);
    mqttPort = preferences.getInt("mqtt_port", DEFAULT_MQTT_PORT);
    mqttUser = preferences.getString("mqtt_user", DEFAULT_MQTT_USER);
    mqttPassword = preferences.getString("mqtt_pass", DEFAULT_MQTT_PASSWORD);
    mqttTopicPrefix = preferences.getString("mqtt_prefix", DEFAULT_MQTT_TOPIC_PREFIX);
    
    // Fan Control Configuration
    fanMinTemp = preferences.getFloat("fan_min_temp", DEFAULT_FAN_MIN_TEMP);
    fanMaxTemp = preferences.getFloat("fan_max_temp", DEFAULT_FAN_MAX_TEMP);
    fanMinSpeed = preferences.getInt("fan_min_speed", DEFAULT_FAN_MIN_SPEED);
    fanAutoIntervalSeconds = preferences.getInt("fan_interval", DEFAULT_FAN_AUTO_INTERVAL_SECONDS);
    if (!isFanAutoIntervalValid(fanAutoIntervalSeconds)) {
        Serial.printf("Invalid saved fan interval %d; using default %d seconds\n",
                      fanAutoIntervalSeconds, DEFAULT_FAN_AUTO_INTERVAL_SECONDS);
        fanAutoIntervalSeconds = DEFAULT_FAN_AUTO_INTERVAL_SECONDS;
    }
    activeSensorCount = preferences.getInt("sensor_count", DEFAULT_SENSOR_COUNT);
    mqttEnabled = preferences.getBool("mqtt_enabled", DEFAULT_MQTT_ENABLED);
    
    preferences.end();
    
    Serial.println("=== Configuration Loaded ===");
    Serial.printf("MQTT Broker: %s:%d\n", mqttBroker.c_str(), mqttPort);
    Serial.printf("MQTT Topic Prefix: %s\n", mqttTopicPrefix.c_str());
    Serial.printf("MQTT Enabled: %s\n", mqttEnabled ? "Yes" : "No");
    Serial.printf("Fan Control: %.1f°C - %.1f°C (Min Speed: %d%%)\n", fanMinTemp, fanMaxTemp, fanMinSpeed);
    Serial.printf("Active Sensors: %d\n", activeSensorCount);
    Serial.printf("Fan update interval: %d seconds\n", fanAutoIntervalSeconds);
}

void saveConfiguration() {
    preferences.begin(PREFS_NAMESPACE, false);
    
    preferences.putString("mqtt_broker", mqttBroker);
    preferences.putInt("mqtt_port", mqttPort);
    preferences.putString("mqtt_user", mqttUser);
    preferences.putString("mqtt_pass", mqttPassword);
    preferences.putString("mqtt_prefix", mqttTopicPrefix);
    preferences.putFloat("fan_min_temp", fanMinTemp);
    preferences.putFloat("fan_max_temp", fanMaxTemp);
    preferences.putInt("fan_min_speed", fanMinSpeed);
    preferences.putInt("fan_interval", fanAutoIntervalSeconds);
    preferences.putBool("mqtt_enabled", mqttEnabled);
    
    preferences.end();
    
    Serial.println("Configuration saved!");
}

// ==================== WiFi Setup ====================

void loadWiFiNetworks() {
    preferences.begin(PREFS_NAMESPACE, false);
    
    wifiNetworkCount = preferences.getInt("wifi_count", 0);
    
    if (wifiNetworkCount == 0) {
        // No saved networks, add default
        wifiNetworks[0].ssid = DEFAULT_WIFI_SSID;
        wifiNetworks[0].password = DEFAULT_WIFI_PASSWORD;
        wifiNetworkCount = 1;
    } else {
        // Load saved networks
        for (int i = 0; i < wifiNetworkCount && i < MAX_WIFI_NETWORKS; i++) {
            String ssidKey = "wifi_ssid_" + String(i);
            String passKey = "wifi_pass_" + String(i);
            wifiNetworks[i].ssid = preferences.getString(ssidKey.c_str(), "");
            wifiNetworks[i].password = preferences.getString(passKey.c_str(), "");
        }
    }
    
    preferences.end();
    
    Serial.printf("Loaded %d WiFi network(s)\n", wifiNetworkCount);
}

void saveWiFiNetworks() {
    preferences.begin(PREFS_NAMESPACE, false);
    
    preferences.putInt("wifi_count", wifiNetworkCount);
    
    for (int i = 0; i < wifiNetworkCount && i < MAX_WIFI_NETWORKS; i++) {
        String ssidKey = "wifi_ssid_" + String(i);
        String passKey = "wifi_pass_" + String(i);
        preferences.putString(ssidKey.c_str(), wifiNetworks[i].ssid);
        preferences.putString(passKey.c_str(), wifiNetworks[i].password);
    }
    
    preferences.end();
    Serial.println("WiFi networks saved!");
}

void startHotspot() {
    Serial.println("Starting WiFi Hotspot...");
    WiFi.mode(WIFI_AP);
    WiFi.softAP(HOTSPOT_SSID, HOTSPOT_PASSWORD);
    
    IPAddress IP = WiFi.softAPIP();
    Serial.print("Hotspot IP address: ");
    Serial.println(IP);
    Serial.printf("SSID: %s\n", HOTSPOT_SSID);
    Serial.printf("Password: %s\n", HOTSPOT_PASSWORD);
    Serial.println("========================================");
    Serial.println("⚠️  HOTSPOT MODE - MQTT DISABLED");
    Serial.println("Configure WiFi via web interface:");
    
    isHotspotMode = true;
}

void setupWiFi() {
    loadWiFiNetworks();
    
    WiFi.mode(WIFI_STA);
    
    // Try to connect 3 times through the complete list
    for (int attempt = 1; attempt <= 3; attempt++) {
        Serial.printf("=== Connection attempt %d/3 ===\n", attempt);
        
        // Try each saved network
        for (int i = 0; i < wifiNetworkCount && i < MAX_WIFI_NETWORKS; i++) {
            if (wifiNetworks[i].ssid.length() == 0) continue;
            
            Serial.printf("Trying WiFi network: %s (attempt %d)\n", 
                         wifiNetworks[i].ssid.c_str(), attempt);
            WiFi.begin(wifiNetworks[i].ssid.c_str(), wifiNetworks[i].password.c_str());
            
            unsigned long startAttempt = millis();
            while (WiFi.status() != WL_CONNECTED && 
                   millis() - startAttempt < WIFI_CONNECT_TIMEOUT) {
                delay(100);
                Serial.print(".");
            }
            
            if (WiFi.status() == WL_CONNECTED) {
                Serial.println();
                Serial.printf("✓ Connected to: %s (on attempt %d)\n", 
                             wifiNetworks[i].ssid.c_str(), attempt);
                Serial.print("IP address: ");
                Serial.println(WiFi.localIP());
                isHotspotMode = false;
                return;
            }
            
            Serial.println(" failed!");
            WiFi.disconnect();
            delay(500); // Short delay before next network
        }
        
        // Delay before next complete attempt
        if (attempt < 3) {
            Serial.println("Waiting 2 seconds before next attempt...");
            delay(2000);
        }
    }
    
    // No network connected after 3 complete attempts, start hotspot
    Serial.println("Could not connect to any WiFi network after 3 attempts!");
    startHotspot();
}

// ==================== MQTT Setup ====================

void setupMQTT() {
    mqttClient.setServer(mqttBroker.c_str(), mqttPort);
    Serial.printf("MQTT configured: %s:%d\n", mqttBroker.c_str(), mqttPort);
}

void reconnectMQTT() {
    // Don't try to connect to MQTT in hotspot mode or if MQTT is disabled
    if (isHotspotMode || !mqttEnabled) {
        return;
    }
    
    if (mqttClient.connected()) return;
    
    // Only try to reconnect every 5 seconds
    if (millis() - lastMqttAttempt < 5000) return;
    lastMqttAttempt = millis();
    
    Serial.print("Attempting MQTT connection...");
    
    String clientId = "ESP32-" + String(WiFi.macAddress());
    
    bool connected;
    if (mqttUser.length() > 0) {
        connected = mqttClient.connect(clientId.c_str(), mqttUser.c_str(), mqttPassword.c_str());
    } else {
        connected = mqttClient.connect(clientId.c_str());
    }
    
    if (connected) {
        Serial.println(" connected!");
    } else {
        Serial.print(" failed, rc=");
        Serial.println(mqttClient.state());
    }
}

// ==================== Fan Control ====================

// Interrupt handlers for RPM measurement
void IRAM_ATTR fan1TachoISR() {
    fan1PulseCount++;
}

void IRAM_ATTR fan2TachoISR() {
    fan2PulseCount++;
}

void setupFan() {
    // Setup PWM for Fan 1
    ledcSetup(PWM_CHANNEL_FAN1, PWM_FREQ, PWM_RESOLUTION);
    ledcAttachPin(FAN1_PWM_PIN, PWM_CHANNEL_FAN1);
    
    // Setup PWM for Fan 2
    ledcSetup(PWM_CHANNEL_FAN2, PWM_FREQ, PWM_RESOLUTION);
    ledcAttachPin(FAN2_PWM_PIN, PWM_CHANNEL_FAN2);
    
    // Setup Tacho pins for RPM feedback with interrupts
    // Use INPUT_PULLUP to enable ESP32's internal pull-up resistors (~45kΩ)
    pinMode(FAN1_TACHO_PIN, INPUT_PULLUP);
    pinMode(FAN2_TACHO_PIN, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(FAN1_TACHO_PIN), fan1TachoISR, FALLING);
    attachInterrupt(digitalPinToInterrupt(FAN2_TACHO_PIN), fan2TachoISR, FALLING);
    
    setFanSpeed(0);
    Serial.println("Dual fan controller initialized with RPM feedback (NF-F12 industrialPPC-2000)");
}

void readFanRPM() {
    unsigned long currentTime = millis();
    unsigned long elapsed = currentTime - lastRpmRead;
    
    // Initialize lastRpmRead on first call
    if (lastRpmRead == 0) {
        lastRpmRead = currentTime;
        return;
    }
    
    if (elapsed >= RPM_READ_INTERVAL) {
        // Disable interrupts while reading counters to avoid race conditions
        noInterrupts();
        unsigned long fan1Pulses = fan1PulseCount;
        unsigned long fan2Pulses = fan2PulseCount;
        fan1PulseCount = 0;
        fan2PulseCount = 0;
        interrupts();
        
        // Noctua fans: 2 pulses per revolution
        // RPM = (pulses / 2) * (60000 / elapsed_ms)
        // Fix: Use float division to avoid integer truncation
        // Simplified: RPM = (pulses * 30000) / elapsed_ms
        
        // Sanity check: Max 2200 RPM means max ~73 pulses/second at 2 PPR
        // Over 1000 pulses/sec = definitely noise!
        float fan1PPS = (float)fan1Pulses / (elapsed / 1000.0);
        float fan2PPS = (float)fan2Pulses / (elapsed / 1000.0);
        
        if (fan1PPS > 100000) {
            Serial.printf("[ERROR] Fan1: %lu pulses in %lu ms (%.0f Hz) - NOISE DETECTED! Using 0 RPM\n", 
                         fan1Pulses, elapsed, fan1PPS);
            fan1RPM = 0;
        } else {
            fan1RPM = (fan1Pulses / 1000 * 60 / 2) / elapsed;
        }
        
        if (fan2PPS > 100000) {
            Serial.printf("[ERROR] Fan2: %lu pulses in %lu ms (%.0f Hz) - NOISE DETECTED! Using 0 RPM\n", 
                         fan2Pulses, elapsed, fan2PPS);
            fan2RPM = 0;
        } else {
            fan2RPM = (fan2Pulses * 1000 * 60 / 2) / elapsed;
        }
        
        // Debug output
        Serial.printf("[RPM] Fan1: %lu pulses in %lu ms = %d RPM | Fan2: %lu pulses in %lu ms = %d RPM\n",
                     fan1Pulses, elapsed, fan1RPM, fan2Pulses, elapsed, fan2RPM);
        
        lastRpmRead = currentTime;
    }
}

void setFanSpeed(int speed) {
    fanSpeed = constrain(speed, 0, 100);
    
    // Apply minimum speed threshold: 0% or >= fanMinSpeed%
    // Prevents fan from stalling at very low speeds
    if (fanSpeed > 0 && fanSpeed < fanMinSpeed) {
        fanSpeed = fanMinSpeed;
    }
    
    if (fanSpeed == 0) {
        // STOP: Detach PWM completely and set pin LOW
        ledcDetachPin(FAN1_PWM_PIN);
        ledcDetachPin(FAN2_PWM_PIN);
        pinMode(FAN1_PWM_PIN, OUTPUT);
        pinMode(FAN2_PWM_PIN, OUTPUT);
        digitalWrite(FAN1_PWM_PIN, LOW);
        digitalWrite(FAN2_PWM_PIN, LOW);
        Serial.println("[PWM] Fan speed: 0% - STOPPED");
    } else {
        // Re-attach PWM channels if they were detached
        ledcAttachPin(FAN1_PWM_PIN, PWM_CHANNEL_FAN1);
        ledcAttachPin(FAN2_PWM_PIN, PWM_CHANNEL_FAN2);
        
        int pwmValue = map(fanSpeed, 0, 100, 0, 255);
        
        // Control both fans with the same speed
        ledcWrite(PWM_CHANNEL_FAN1, pwmValue);
        ledcWrite(PWM_CHANNEL_FAN2, pwmValue);
        
        Serial.printf("[PWM] Fan speed: %d%% -> PWM value: %d/255\n", fanSpeed, pwmValue);
    }
}

// ==================== Temperature Reading ====================

void readTemperatures() {
    sensors.requestTemperatures();
    int deviceCount = sensors.getDeviceCount();
    
    for (int i = 0; i < MAX_SENSORS; i++) {
        if (i < deviceCount && i < activeSensorCount) {
            float temp = sensors.getTempCByIndex(i);
            
            // Plausibility check: Only accept values between 0°C and 80°C
            // 85°C is a common DS18B20 error value (sensor disconnected/error)
            if (temp != DEVICE_DISCONNECTED_C && temp >= 0.0 && temp <= 80.0) {
                temperatures[i] = temp;
            } else {
                temperatures[i] = -999.0;
            }
        } else {
            temperatures[i] = -999.0;
        }
    }
}

// ==================== Fan Speed Calculation ====================

void calculateFanSpeed() {
    if (manualMode) {
        setFanSpeed(manualFanSpeed);
        return;
    }
    
    // Find maximum temperature from available sensors
    float maxTemp = -999.0;
    bool hasValidTemp = false;
    
    for (int i = 0; i < activeSensorCount; i++) {
        if (temperatures[i] > -999.0) {
            hasValidTemp = true;
            if (temperatures[i] > maxTemp) {
                maxTemp = temperatures[i];
            }
        }
    }
    
    int targetSpeed = automaticFanControl.update(
        maxTemp, hasValidTemp, fanMinTemp, fanMaxTemp, fanMinSpeed, fanSpeed,
        millis(), static_cast<uint32_t>(fanAutoIntervalSeconds) * 1000U);
    if (targetSpeed != fanSpeed) {
        setFanSpeed(targetSpeed);
    }
}

// ==================== MQTT Publishing ====================

void publishToMQTT() {
    // Don't publish in hotspot mode
    if (isHotspotMode) {
        return;
    }
    
    if (!mqttClient.connected()) {
        reconnectMQTT();
        if (!mqttClient.connected()) return;
    }
    
    unsigned long now = millis();
    bool shouldPublish = false;
    
    // Check if regular interval passed
    if (now - lastMqttUpdate >= MQTT_REGULAR_INTERVAL) {
        shouldPublish = true;
    }
    // Check if minimum interval passed and values changed significantly
    else if (now - lastMqttUpdate >= MQTT_MIN_INTERVAL) {
        // Check temperature changes > 1%
        for (int i = 0; i < activeSensorCount; i++) {
            if (temperatures[i] > -999.0 && lastMqttTemps[i] > -999.0) {
                float change = abs((temperatures[i] - lastMqttTemps[i]) / lastMqttTemps[i] * 100.0);
                if (change > MQTT_CHANGE_THRESHOLD) {
                    shouldPublish = true;
                    break;
                }
            }
        }
        
        // Check fan speed change
        if (abs(fanSpeed - lastMqttFanSpeed) >= 1) {
            shouldPublish = true;
        }
    }
    
    if (!shouldPublish) return;
    
    // Publish temperatures
    for (int i = 0; i < activeSensorCount; i++) {
        if (temperatures[i] > -999.0) {
            String topic = mqttTopicPrefix + "/temperature" + String(i + 1);
            String payload = String(temperatures[i], 1);
            mqttClient.publish(topic.c_str(), payload.c_str(), true);
            lastMqttTemps[i] = temperatures[i];
        }
    }
    
    // Publish fan speed (target PWM %)
    String fanTopic = mqttTopicPrefix + "/fan/speed";
    String fanPayload = String(fanSpeed);
    mqttClient.publish(fanTopic.c_str(), fanPayload.c_str(), true);
    lastMqttFanSpeed = fanSpeed;
    
    lastMqttUpdate = now;
    
    Serial.print("Published to MQTT: ");
    for (int i = 0; i < activeSensorCount; i++) {
        if (temperatures[i] > -999.0) {
            Serial.printf("T%d=%.1f°C ", i+1, temperatures[i]);
        }
    }
    Serial.printf("| Fan=%d%%\n", fanSpeed);
}

// ==================== File System ====================

void setupFileSystem() {
    if (!LittleFS.begin()) {
        Serial.println("An Error has occurred while mounting LittleFS");
        return;
    }
    Serial.println("LittleFS mounted successfully");
}

String readFile(const char* path) {
    File file = LittleFS.open(path, "r");
    if (!file) {
        Serial.printf("Failed to open file: %s\n", path);
        return String();
    }
    String content = file.readString();
    file.close();
    return content;
}

// ==================== Web Server ====================

void setupWebServer() {
    // Serve main page
    server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
        String html = readFile("/index.html");
        if (html.length() > 0) {
            request->send(200, "text/html; charset=utf-8", html);
        } else {
            request->send(404, "text/plain", "File not found");
        }
    });
    
    // Serve CSS
    server.on("/style.css", HTTP_GET, [](AsyncWebServerRequest *request){
        String css = readFile("/style.css");
        if (css.length() > 0) {
            request->send(200, "text/css; charset=utf-8", css);
        } else {
            request->send(404, "text/plain", "CSS file not found");
        }
    });
    
    // Serve JavaScript
    server.on("/script.js", HTTP_GET, [](AsyncWebServerRequest *request){
        String js = readFile("/script.js");
        if (js.length() > 0) {
            request->send(200, "application/javascript; charset=utf-8", js);
        } else {
            request->send(404, "text/plain", "JS file not found");
        }
    });
    
    // API: Get current data
    server.on("/api/data", HTTP_GET, [](AsyncWebServerRequest *request){
        DynamicJsonDocument doc(1024);
        
        // Temperatures (all 5 possible sensors)
        for (int i = 0; i < MAX_SENSORS; i++) {
            String key = "temp" + String(i + 1);
            doc[key] = temperatures[i];
        }
        
        doc["fanSpeed"] = fanSpeed;          // Target PWM speed
        doc["fan1RPM"] = fan1RPM;            // Actual Fan 1 RPM
        doc["fan2RPM"] = fan2RPM;            // Actual Fan 2 RPM
        doc["activeSensorCount"] = activeSensorCount;
        doc["manualMode"] = manualMode;
        doc["manualFanSpeed"] = manualFanSpeed;
        doc["fanMinTemp"] = fanMinTemp;
        doc["fanMaxTemp"] = fanMaxTemp;
        doc["fanMinSpeed"] = fanMinSpeed;    // Minimum fan speed %
        doc["fanAutoIntervalSeconds"] = fanAutoIntervalSeconds;
        doc["mqttBroker"] = mqttBroker;
        doc["mqttPort"] = mqttPort;
        doc["mqttUser"] = mqttUser;
        doc["mqttTopicPrefix"] = mqttTopicPrefix;
        doc["mqttConnected"] = mqttClient.connected();
        doc["mqttEnabled"] = mqttEnabled;    // MQTT enable/disable
        doc["uptime"] = millis() / 1000;
        doc["ipAddress"] = WiFi.localIP().toString();
        
        String response;
        serializeJson(doc, response);
        request->send(200, "application/json", response);
    });
    
    // API: Set fan manual control
    server.on("/api/fan", HTTP_POST, [](AsyncWebServerRequest *request){}, 
              NULL, [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total){
        DynamicJsonDocument doc(200);
        deserializeJson(doc, (char*)data);
        
        if (doc.containsKey("manual")) {
            manualMode = doc["manual"];
        }
        if (doc.containsKey("speed")) {
            manualFanSpeed = doc["speed"];
        }
        
        calculateFanSpeed(); // Update fan immediately
        
        DynamicJsonDocument response(100);
        response["success"] = true;
        response["manualMode"] = manualMode;
        response["fanSpeed"] = fanSpeed;
        
        String responseStr;
        serializeJson(response, responseStr);
        request->send(200, "application/json", responseStr);
    });
    
    // API: Update configuration
    server.on("/api/config", HTTP_POST, [](AsyncWebServerRequest *request){}, 
              NULL, [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total){
        DynamicJsonDocument doc(512);
        deserializeJson(doc, (char*)data);
        
        if (doc.containsKey("fanAutoIntervalSeconds") &&
            (!doc["fanAutoIntervalSeconds"].is<int>() ||
             !isFanAutoIntervalValid(doc["fanAutoIntervalSeconds"].as<int>()))) {
            request->send(400, "application/json",
                          "{\"success\":false,\"message\":\"Fan interval must be an integer between 2 and 3600 seconds\"}");
            return;
        }

        bool needsMqttReconnect = false;
        
        // Update MQTT settings
        if (doc.containsKey("mqttBroker")) {
            String newBroker = doc["mqttBroker"].as<String>();
            if (newBroker != mqttBroker) {
                mqttBroker = newBroker;
                needsMqttReconnect = true;
            }
        }
        if (doc.containsKey("mqttPort")) {
            int newPort = doc["mqttPort"];
            if (newPort != mqttPort) {
                mqttPort = newPort;
                needsMqttReconnect = true;
            }
        }
        if (doc.containsKey("mqttUser")) {
            mqttUser = doc["mqttUser"].as<String>();
        }
        if (doc.containsKey("mqttPassword")) {
            mqttPassword = doc["mqttPassword"].as<String>();
        }
        if (doc.containsKey("mqttTopicPrefix")) {
            mqttTopicPrefix = doc["mqttTopicPrefix"].as<String>();
        }
        
        // Update fan control settings
        if (doc.containsKey("fanMinTemp")) {
            fanMinTemp = doc["fanMinTemp"];
        }
        if (doc.containsKey("fanMaxTemp")) {
            fanMaxTemp = doc["fanMaxTemp"];
        }
        if (doc.containsKey("fanMinSpeed")) {
            int newMinSpeed = doc["fanMinSpeed"];
            fanMinSpeed = constrain(newMinSpeed, 0, 100);
        }
        if (doc.containsKey("fanAutoIntervalSeconds")) {
            fanAutoIntervalSeconds = doc["fanAutoIntervalSeconds"];
        }
        
        // Update MQTT enabled/disabled
        if (doc.containsKey("mqttEnabled")) {
            bool newMqttEnabled = doc["mqttEnabled"];
            if (newMqttEnabled != mqttEnabled) {
                mqttEnabled = newMqttEnabled;
                if (!mqttEnabled && mqttClient.connected()) {
                    mqttClient.disconnect();
                    Serial.println("MQTT disabled by user");
                } else if (mqttEnabled) {
                    Serial.println("MQTT enabled by user");
                    needsMqttReconnect = true;
                }
            }
        }
        
        // Update sensor count
        if (doc.containsKey("activeSensorCount")) {
            int newCount = doc["activeSensorCount"];
            activeSensorCount = constrain(newCount, 1, MAX_SENSORS);
            preferences.begin(PREFS_NAMESPACE, false);
            preferences.putInt("sensor_count", activeSensorCount);
            preferences.end();
        }
        
        saveConfiguration();
        
        if (needsMqttReconnect) {
            mqttClient.disconnect();
            setupMQTT();
        }
        
        DynamicJsonDocument response(100);
        response["success"] = true;
        response["message"] = "Configuration updated";
        
        String responseStr;
        serializeJson(response, responseStr);
        request->send(200, "application/json", responseStr);
    });
    
    // API: Restart device
    server.on("/api/restart", HTTP_POST, [](AsyncWebServerRequest *request){
        DynamicJsonDocument response(100);
        response["success"] = true;
        response["message"] = "Restarting in 2 seconds...";
        
        String responseStr;
        serializeJson(response, responseStr);
        request->send(200, "application/json", responseStr);
        
        delay(2000);
        ESP.restart();
    });
    
    // API: Get WiFi networks
    server.on("/api/wifi/list", HTTP_GET, [](AsyncWebServerRequest *request){
        DynamicJsonDocument doc(1024);
        doc["isHotspotMode"] = isHotspotMode;
        doc["connectedSSID"] = WiFi.SSID();
        doc["count"] = wifiNetworkCount;
        
        JsonArray networks = doc.createNestedArray("networks");
        for (int i = 0; i < wifiNetworkCount && i < MAX_WIFI_NETWORKS; i++) {
            JsonObject net = networks.createNestedObject();
            net["ssid"] = wifiNetworks[i].ssid;
            net["hasPassword"] = (wifiNetworks[i].password.length() > 0);
        }
        
        String response;
        serializeJson(doc, response);
        request->send(200, "application/json", response);
    });
    
    // API: Add WiFi network
    server.on("/api/wifi/add", HTTP_POST, [](AsyncWebServerRequest *request){}, 
              NULL, [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total){
        DynamicJsonDocument doc(512);
        deserializeJson(doc, (char*)data);
        
        if (wifiNetworkCount >= MAX_WIFI_NETWORKS) {
            DynamicJsonDocument response(100);
            response["success"] = false;
            response["message"] = "Maximum number of networks reached";
            
            String responseStr;
            serializeJson(response, responseStr);
            request->send(400, "application/json", responseStr);
            return;
        }
        
        String ssid = doc["ssid"].as<String>();
        String password = doc["password"].as<String>();
        
        // Check if SSID already exists
        for (int i = 0; i < wifiNetworkCount; i++) {
            if (wifiNetworks[i].ssid == ssid) {
                // Update password
                wifiNetworks[i].password = password;
                saveWiFiNetworks();
                
                DynamicJsonDocument response(100);
                response["success"] = true;
                response["message"] = "Network updated";
                
                String responseStr;
                serializeJson(response, responseStr);
                request->send(200, "application/json", responseStr);
                return;
            }
        }
        
        // Add new network
        wifiNetworks[wifiNetworkCount].ssid = ssid;
        wifiNetworks[wifiNetworkCount].password = password;
        wifiNetworkCount++;
        
        saveWiFiNetworks();
        
        DynamicJsonDocument response(100);
        response["success"] = true;
        response["message"] = "Network added. Restart to connect.";
        
        String responseStr;
        serializeJson(response, responseStr);
        request->send(200, "application/json", responseStr);
    });
    
    // API: Delete WiFi network
    server.on("/api/wifi/delete", HTTP_POST, [](AsyncWebServerRequest *request){}, 
              NULL, [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total){
        DynamicJsonDocument doc(256);
        deserializeJson(doc, (char*)data);
        
        String ssid = doc["ssid"].as<String>();
        
        // Find and remove network
        for (int i = 0; i < wifiNetworkCount; i++) {
            if (wifiNetworks[i].ssid == ssid) {
                // Shift remaining networks
                for (int j = i; j < wifiNetworkCount - 1; j++) {
                    wifiNetworks[j] = wifiNetworks[j + 1];
                }
                wifiNetworkCount--;
                
                saveWiFiNetworks();
                
                DynamicJsonDocument response(100);
                response["success"] = true;
                response["message"] = "Network deleted";
                
                String responseStr;
                serializeJson(response, responseStr);
                request->send(200, "application/json", responseStr);
                return;
            }
        }
        
        DynamicJsonDocument response(100);
        response["success"] = false;
        response["message"] = "Network not found";
        
        String responseStr;
        serializeJson(response, responseStr);
        request->send(404, "application/json", responseStr);
    });
    
    // API: Scan WiFi networks
    server.on("/api/wifi/scan", HTTP_GET, [](AsyncWebServerRequest *request){
        int n = WiFi.scanNetworks();
        
        DynamicJsonDocument doc(2048);
        JsonArray networks = doc.createNestedArray("networks");
        
        for (int i = 0; i < n && i < 20; i++) {
            JsonObject net = networks.createNestedObject();
            net["ssid"] = WiFi.SSID(i);
            net["rssi"] = WiFi.RSSI(i);
            net["encryption"] = (WiFi.encryptionType(i) == WIFI_AUTH_OPEN) ? "open" : "encrypted";
        }
        
        String response;
        serializeJson(doc, response);
        request->send(200, "application/json", response);
    });
    
    server.begin();
    Serial.printf("Web server started on http://%s\n", WiFi.localIP().toString().c_str());
}

// ==================== Setup ====================

void setup() {
    Serial.begin(115200);
    Serial.println("\n=== ESP32 Rack Fan Controller ===");
    
    // Load configuration
    loadConfiguration();
    
    // Initialize filesystem
    setupFileSystem();
    
    // Initialize temperature sensors
    sensors.begin();
    int deviceCount = sensors.getDeviceCount();
    Serial.printf("Found %d temperature sensors\n", deviceCount);
    
    // Setup fan
    setupFan();
    
    // Connect to WiFi
    setupWiFi();
    
    // Setup MQTT
    setupMQTT();
    
    // Setup web server
    setupWebServer();
    
    Serial.println("System ready!");
    Serial.printf("Access web interface at: http://%s\n", WiFi.localIP().toString().c_str());
}

// ==================== Loop ====================

void loop() {
    // Maintain MQTT connection (only in normal WiFi mode)
    if (!isHotspotMode) {
        if (!mqttClient.connected()) {
            reconnectMQTT();
        }
        mqttClient.loop();
    }
    
    // Read temperatures
    if (millis() - lastTempRead > TEMP_READ_INTERVAL) {
        readTemperatures();
        calculateFanSpeed();
        lastTempRead = millis();
        
        // Print debug info
        Serial.print("Temps: ");
        for (int i = 0; i < activeSensorCount; i++) {
            if (temperatures[i] > -999) {
                Serial.printf("T%d=%.1f°C ", i+1, temperatures[i]);
            }
        }
        Serial.printf("| Fan: %d%% (Fan1=%d RPM, Fan2=%d RPM) ", fanSpeed, fan1RPM, fan2RPM);
        Serial.printf("| Mode: %s\n", manualMode ? "MANUAL" : "AUTO");
    }
    
    // Read fan RPM
    readFanRPM();
    
    // Publish to MQTT
    publishToMQTT();
    
    delay(100);
}
