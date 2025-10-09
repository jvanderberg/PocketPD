#ifndef ARDUINO_MOCK_H
#define ARDUINO_MOCK_H

// Minimal Arduino types for native testing
#include <stdint.h>
#include <math.h>

typedef uint8_t byte;
typedef bool boolean;

// Action constructors call millis(), but tests always override action.timestamp
// This just needs to compile - the return value doesn't matter for tests
inline unsigned long millis() { return 0; }

#endif // ARDUINO_MOCK_H
