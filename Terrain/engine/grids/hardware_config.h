// Terrain: the parts of grids/hardware_config.h the pattern generator uses (the LED bits). The rest of the original
// file declares the module's pins, ADC and serial port, which the Mac has no use for.
#ifndef GRIDS_HARDWARE_CONFIG_H_
#define GRIDS_HARDWARE_CONFIG_H_

#include "avrlib/base.h"

namespace grids {

enum AdcChannel {
  ADC_CHANNEL_X_CV,
  ADC_CHANNEL_Y_CV,
  ADC_CHANNEL_RANDOMNESS_CV,
  ADC_CHANNEL_BD_DENSITY_CV,
  ADC_CHANNEL_SD_DENSITY_CV,
  ADC_CHANNEL_HH_DENSITY_CV,
  ADC_CHANNEL_TEMPO,
  ADC_CHANNEL_LAST
};

enum LedBits {
  LED_CLOCK = 1,
  LED_BD = 8,
  LED_SD = 4,
  LED_HH = 2,
  LED_ALL = LED_CLOCK | LED_BD | LED_SD | LED_HH
};

enum InputBits {
  INPUT_CLOCK = 2,
  INPUT_RESET = 4,
  INPUT_SW_RESET = 8
};

}  // namespace grids

#endif  // GRIDS_HARDWARE_CONFIG_H_
