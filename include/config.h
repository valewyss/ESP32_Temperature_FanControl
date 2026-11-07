// WiFi Configuration
#define MAX_WIFI_NETWORKS 5
#define WIFI_CONNECT_TIMEOUT 10000  // 10 seconds per network
#define HOTSPOT_SSID "ESP32-Rack-Setup"
#define HOTSPOT_PASSWORD "configure123"

// Default WiFi Network (Fallback)
//#define DEFAULT_WIFI_SSID "WLAN-NAME"
//#define DEFAULT_WIFI_PASSWORD "wlan-password"
#define DEFAULT_WIFI_SSID "tekniverKKo"
#define DEFAULT_WIFI_PASSWORD "OLENtae7"

// Default MQTT Configuration
#define DEFAULT_MQTT_BROKER "192.168.1.15"
#define DEFAULT_MQTT_PORT 1883
#define DEFAULT_MQTT_USER ""
#define DEFAULT_MQTT_PASSWORD ""
#define DEFAULT_MQTT_TOPIC_PREFIX "esp/rack"

// Default Fan Control Configuration
#define DEFAULT_FAN_MIN_TEMP 25.0f
#define DEFAULT_FAN_MAX_TEMP 40.0f
#define DEFAULT_FAN_MIN_SPEED 15  // Minimum PWM % (0-100) - fan won't run below this
#define DEFAULT_FAN_AUTO_INTERVAL_SECONDS 60
#define DEFAULT_SENSOR_COUNT 2  // Default number of active sensors (1-5)
#define DEFAULT_MQTT_ENABLED true  // Enable MQTT by default

// Hardware Configuration
#define ONE_WIRE_BUS 4          // DS18B20 Temperature sensors
#define MAX_SENSORS 5           // Maximum number of temperature sensors

// Dual Fan Configuration (Noctua NF-F12 industrialPPC-2000 PWM)
// PWM pins grouped together, Tacho pins far away to avoid EMI coupling
#define FAN1_PWM_PIN 5          // Fan 1 PWM control (GPIO 5)
#define FAN2_PWM_PIN 18         // Fan 2 PWM control (GPIO 18)
#define FAN1_TACHO_PIN 32       // Fan 1 Tachometer - far from PWM! (GPIO 32)
#define FAN2_TACHO_PIN 33       // Fan 2 Tachometer - far from PWM! (GPIO 33)

#define TEMPERATURE_PRECISION 12

// PWM Configuration
#define PWM_FREQ 25000
#define PWM_RESOLUTION 8
#define PWM_CHANNEL_FAN1 0
#define PWM_CHANNEL_FAN2 1

// Fan minimum speed threshold
// Most PWM fans cannot reliably run below 10-20% duty cycle
// Below this value, set to 0% (stop fan)
#define FAN_MIN_SPEED_PERCENT 10  // Minimum PWM % (0 = off, or >= 10%)

// Network Configuration
#define HTTP_PORT 80
#define DEVICE_NAME "ESP32-Rack-Controller"

// Update Intervals (milliseconds)
#define TEMP_READ_INTERVAL 2000      // Read sensors every 2 seconds
#define RPM_READ_INTERVAL 1000       // Read fan RPM every second
#define MQTT_MIN_INTERVAL 5000       // Min 5 seconds between MQTT updates
#define MQTT_REGULAR_INTERVAL 60000  // Regular MQTT update every minute
#define MQTT_CHANGE_THRESHOLD 1.0f   // Send if > 1% change

// EEPROM/Preferences Configuration
#define PREFS_NAMESPACE "fanctrl"
