// The unchanged module code, driven as grids.cc drives it (reference/grids_driver.cc).
#pragma once
#include <stdint.h>
void RefInit(uint8_t options_byte);
void RefOptions(uint8_t options_byte);
void RefPots(uint8_t x, uint8_t y, uint8_t randomness, const uint8_t* density, uint8_t tempo_adc);
uint8_t RefIsr(bool clock_in, bool reset_in, bool button);
