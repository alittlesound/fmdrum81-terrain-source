// The unchanged module code (reference/grids/, reference/avrlib/) driven the way grids.cc drives it, for
// compare_original.cc. The functions below are grids.cc's, copied as they are, with the hardware reads replaced
// by the test's inputs (pins, ADC). Built with the namespaces renamed (grids_ref, avrlib_ref), so it links next to
// the Mac engine.
#include <avr/eeprom.h>
#include "avrlib/op.h"
#include "grids/clock.h"
#include "grids/hardware_config.h"
#include "grids/pattern_generator.h"
#include "reference/grids_driver.h"

using namespace avrlib;
using namespace grids;

uint8_t test_eeprom[2];

namespace {

// The test's stand-ins for the module's input pins (active low, as on the module) and ADC.
uint8_t g_pins = 0xff;
uint8_t g_adc[8];
struct { uint8_t Read() { return g_pins; } } inputs;
struct { uint8_t Read8(uint8_t i) { return g_adc[i]; } } adc;
struct { bool readable() { return false; } uint8_t ImmediateRead() { return 0; } } midi;

// ---- from grids.cc
uint32_t tap_duration = 0;
int8_t swing_amount;
enum Parameter { PARAMETER_NONE, PARAMETER_WAITING };
volatile Parameter parameter = PARAMETER_NONE;
volatile bool long_press_detected = false;

uint8_t ticks_granularity[] = { 6, 3, 1 };

inline void HandleClockResetInputs() {
  static uint8_t previous_inputs;
  
  uint8_t inputs_value = ~inputs.Read();
  uint8_t num_ticks = 0;
  uint8_t increment = ticks_granularity[pattern_generator.clock_resolution()];
  
  // CLOCK
  if (clock.bpm() < 40 && !clock.locked()) {
    if ((inputs_value & INPUT_CLOCK) && !(previous_inputs & INPUT_CLOCK)) {
      num_ticks = increment;
    }
    if (!(inputs_value & INPUT_CLOCK) && (previous_inputs & INPUT_CLOCK)) {
      pattern_generator.ClockFallingEdge();
    }
    if (midi.readable()) {
      uint8_t byte = midi.ImmediateRead();
      if (byte == 0xf8) {
        num_ticks = 1;
      } else if (byte == 0xfa) {
        pattern_generator.Reset();
      }
    }
  } else {
    clock.Tick();
    clock.Wrap(swing_amount);
    if (clock.raising_edge()) {
      num_ticks = increment;
    }
    if (clock.past_falling_edge()) {
      pattern_generator.ClockFallingEdge();
    }
  }

  // RESET
  if ((inputs_value & INPUT_RESET) && !(previous_inputs & INPUT_RESET)) {
    pattern_generator.Reset();

    // !! HACK AHEAD !! (see grids.cc)
    if (pattern_generator.factory_testing() ||
        clock.bpm() >= 40 ||
        clock.locked()) {
      pattern_generator.Retrigger();
      clock.Reset();
    }
  }
  previous_inputs = inputs_value;
  
  if (num_ticks) {
    swing_amount = pattern_generator.swing_amount();
    pattern_generator.TickClock(num_ticks);
  }
}

enum SwitchState {
  SWITCH_STATE_JUST_PRESSED = 0xfe,
  SWITCH_STATE_PRESSED = 0x00,
  SWITCH_STATE_JUST_RELEASED = 0x01,
  SWITCH_STATE_RELEASED = 0xff
};

inline void HandleTapButton() {
  static uint8_t switch_state = 0xff;
  static uint16_t switch_hold_time = 0;
  
  switch_state = switch_state << 1;
  if (inputs.Read() & INPUT_SW_RESET) {
    switch_state |= 1;
  }
  
  if (switch_state == SWITCH_STATE_JUST_PRESSED) {
    if (parameter == PARAMETER_NONE) {
      if (!pattern_generator.tap_tempo()) {
        pattern_generator.Reset();
        if (pattern_generator.factory_testing() ||
            clock.bpm() >= 40 ||
            clock.locked()) {
          clock.Reset();
        }
      } else {
        // (tap tempo: not used by the plug-in)
      }
    }
    switch_hold_time = 0;
  } else if (switch_state == SWITCH_STATE_PRESSED) {
    ++switch_hold_time;
    if (switch_hold_time == 500) {
      long_press_detected = true;
    }
  }
}

// ISR(TIMER2_COMPA_vect), without the LEDs and the ADC scan (the test sets the ADC directly).
uint8_t Isr() {
  static uint8_t switch_debounce_prescaler;
  
  ++tap_duration;
  ++switch_debounce_prescaler;
  if (switch_debounce_prescaler >= 10) {
    // Debounce RESET/TAP switch and perform switch action.
    HandleTapButton();
    switch_debounce_prescaler = 0;
  }
  
  HandleClockResetInputs();
  pattern_generator.IncrementPulseCounter();
  return pattern_generator.state();
}

// ScanPots(), outside the settings menu.
void ScanPots() {
  uint8_t bpm = adc.Read8(ADC_CHANNEL_TEMPO);
  bpm = U8U8MulShift8(bpm, 220) + 20;
  if (bpm != clock.bpm() && !clock.locked()) {
    clock.Update(bpm, pattern_generator.clock_resolution());
  }
  PatternGeneratorSettings* settings = pattern_generator.mutable_settings();
  settings->options.drums.x = ~adc.Read8(ADC_CHANNEL_X_CV);
  settings->options.drums.y = ~adc.Read8(ADC_CHANNEL_Y_CV);
  settings->options.drums.randomness = ~adc.Read8(ADC_CHANNEL_RANDOMNESS_CV);
  settings->density[0] = ~adc.Read8(ADC_CHANNEL_BD_DENSITY_CV);
  settings->density[1] = ~adc.Read8(ADC_CHANNEL_SD_DENSITY_CV);
  settings->density[2] = ~adc.Read8(ADC_CHANNEL_HH_DENSITY_CV);
}

}  // namespace

void RefInit(uint8_t options_byte) {
  test_eeprom[0] = options_byte;
  test_eeprom[1] = 4;            // powered on before: no factory-test behaviour
  clock.Init();
  pattern_generator.Init();
  clock.Update(120, pattern_generator.clock_resolution());
}

void RefPots(uint8_t x, uint8_t y, uint8_t randomness, const uint8_t* density, uint8_t tempo_adc) {
  g_adc[ADC_CHANNEL_X_CV] = ~x;
  g_adc[ADC_CHANNEL_Y_CV] = ~y;
  g_adc[ADC_CHANNEL_RANDOMNESS_CV] = ~randomness;
  g_adc[ADC_CHANNEL_BD_DENSITY_CV] = ~density[0];
  g_adc[ADC_CHANNEL_SD_DENSITY_CV] = ~density[1];
  g_adc[ADC_CHANNEL_HH_DENSITY_CV] = ~density[2];
  g_adc[ADC_CHANNEL_TEMPO] = tempo_adc;
  ScanPots();
}

void RefOptions(uint8_t options_byte) {
  Options o; o.unpack(options_byte);
  pattern_generator.set_output_mode(o.output_mode);
  pattern_generator.set_swing(o.swing);
  pattern_generator.set_gate_mode(o.gate_mode);
}

uint8_t RefIsr(bool clock_in, bool reset_in, bool button) {
  uint8_t pins = 0xff;
  if (clock_in) pins &= ~INPUT_CLOCK;
  if (reset_in) pins &= ~INPUT_RESET;
  if (button) pins &= ~INPUT_SW_RESET;
  g_pins = pins;
  return Isr();
}
