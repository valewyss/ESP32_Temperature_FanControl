#include <cassert>
#include <cstdint>
#include "../../include/fan_control.h"

int main() {
    assert(!isFanAutoIntervalValid(1));
    assert(isFanAutoIntervalValid(2));
    assert(isFanAutoIntervalValid(3600));
    assert(!isFanAutoIntervalValid(3601));

    constexpr uint32_t interval = 60000;
    AutomaticFanControl control;

    // The first valid reading is applied immediately, rounded to 1%.
    assert(control.update(30.1f, true, 25.0f, 40.0f, 15, 0, 1000, interval) == 34);
    assert(control.update(31.0f, true, 25.0f, 40.0f, 15, 34, 60999, interval) == 34);
    assert(control.update(31.0f, true, 25.0f, 40.0f, 15, 34, 61000, interval) == 40);
    assert(control.update(29.0f, true, 25.0f, 40.0f, 15, 40, 61001, interval) == 40);

    // High temperature bypasses the interval; cooling down does not.
    assert(control.update(40.0f, true, 25.0f, 40.0f, 15, 40, 62000, interval) == 100);
    assert(control.update(30.0f, true, 25.0f, 40.0f, 15, 100, 62001, interval) == 100);
    assert(control.update(30.0f, true, 25.0f, 40.0f, 15, 100, 122000, interval) == 33);

    // Sensor loss preserves the existing stop behavior; recovery is immediate.
    assert(control.update(-999.0f, false, 25.0f, 40.0f, 15, 33, 122001, interval) == 0);
    assert(control.update(26.0f, true, 25.0f, 40.0f, 15, 0, 122002, interval) == 15);
    assert(control.update(25.0f, true, 25.0f, 40.0f, 15, 15, 182002, interval) == 0);

    // Time comparisons work across the 32-bit millisecond counter rollover.
    AutomaticFanControl rollover;
    assert(rollover.update(30.0f, true, 25.0f, 40.0f, 15, 0, UINT32_MAX - 100, interval) == 33);
    assert(rollover.update(31.0f, true, 25.0f, 40.0f, 15, 33, 59898, interval) == 33);
    assert(rollover.update(31.0f, true, 25.0f, 40.0f, 15, 33, 59899, interval) == 40);

    AutomaticFanControl configurable;
    assert(configurable.update(30.0f, true, 25.0f, 40.0f, 15, 0, 1000, 2000) == 33);
    assert(configurable.update(31.0f, true, 25.0f, 40.0f, 15, 33, 2999, 2000) == 33);
    assert(configurable.update(31.0f, true, 25.0f, 40.0f, 15, 33, 3000, 2000) == 40);
    assert(configurable.update(32.0f, true, 25.0f, 40.0f, 15, 40, 3602999, 3600000) == 40);
    assert(configurable.update(32.0f, true, 25.0f, 40.0f, 15, 40, 3603000, 3600000) == 47);
}
