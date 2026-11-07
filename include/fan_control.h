#pragma once

#include <cmath>
#include <cstdint>

constexpr int FAN_AUTO_INTERVAL_MIN_SECONDS = 2;
constexpr int FAN_AUTO_INTERVAL_MAX_SECONDS = 3600;

inline bool isFanAutoIntervalValid(int seconds) {
    return seconds >= FAN_AUTO_INTERVAL_MIN_SECONDS &&
           seconds <= FAN_AUTO_INTERVAL_MAX_SECONDS;
}

class AutomaticFanControl {
public:
    int update(float maxTemp, bool hasValidTemp, float minTemp, float maxSetTemp,
               int minSpeed, int currentSpeed, uint32_t now, uint32_t interval) {
        int targetSpeed = 0;
        if (hasValidTemp) {
            if (maxTemp >= maxSetTemp) {
                targetSpeed = 100;
            } else if (maxTemp > minTemp) {
                targetSpeed = static_cast<int>(std::round(
                    (maxTemp - minTemp) / (maxSetTemp - minTemp) * 100.0f));
                if (targetSpeed > 0 && targetSpeed < minSpeed) {
                    targetSpeed = minSpeed;
                }
            }
        }

        const bool emergency = hasValidTemp && maxTemp >= maxSetTemp;
        const bool recovering = hasValidTemp && !hadValidTemp;
        hadValidTemp = hasValidTemp;

        if (targetSpeed == currentSpeed) {
            return currentSpeed;
        }
        if (hasValidTemp && !emergency && !recovering && hasChanged &&
            static_cast<uint32_t>(now - lastChange) < interval) {
            return currentSpeed;
        }

        lastChange = now;
        hasChanged = true;
        return targetSpeed;
    }

private:
    uint32_t lastChange = 0;
    bool hasChanged = false;
    bool hadValidTemp = false;
};
