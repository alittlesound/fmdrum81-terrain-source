// Test stand-in for avr-libc's EEPROM access: the module's settings byte and power-on counter, in memory.
#ifndef TERRAIN_TEST_AVR_EEPROM_H_
#define TERRAIN_TEST_AVR_EEPROM_H_
#include <stdint.h>
extern uint8_t test_eeprom[2];
inline uint8_t eeprom_read_byte(const uint8_t* a) { return test_eeprom[(uintptr_t)a]; }
inline void eeprom_write_byte(uint8_t* a, uint8_t v) { test_eeprom[(uintptr_t)a] = v; }
#endif
