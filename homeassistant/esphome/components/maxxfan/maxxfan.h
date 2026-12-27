#pragma once

#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/fan/fan.h"
#include "esphome/components/switch/switch.h"
#include "esphome/core/component.h"
#include "esphome/core/gpio.h"
#include "esphome/core/helpers.h"
#include "esphome/core/preferences.h"

namespace esphome {
namespace maxxfan {

/// What the fan does. The defaults are the state a MaxxFan wakes up in when its 12V supply returns.
struct FanState {
  bool power{false};
  uint8_t speed{4};         // 1-10
  bool exhaust{true};       // false = intake
  bool cover_open{false};
};

/// Presses the wall-control buttons until the fan matches what was asked for.
///
/// The fan cannot report its state, so `actual_` counts the presses sent so far and is saved to flash with
/// each one. Commands only change `target_`; loop() then presses one button at a time to close the gap.
class MaxxFan : public Component {
 public:
  explicit MaxxFan(uint32_t preference_key) : preference_key_(preference_key) {}

  void set_power_pin(GPIOPin *pin) { this->power_pin_ = pin; }
  void set_up_pin(GPIOPin *pin) { this->up_pin_ = pin; }
  void set_down_pin(GPIOPin *pin) { this->down_pin_ = pin; }
  void set_direction_pin(GPIOPin *pin) { this->direction_pin_ = pin; }
  void set_shares_power_with_fan(bool shares) { this->shares_power_with_fan_ = shares; }
  void set_fan_supply(binary_sensor::BinarySensor *supply) { this->fan_supply_ = supply; }
  void set_fan(fan::Fan *fan) { this->fan_ = fan; }
  void set_cover_switch(switch_::Switch *cover) { this->cover_switch_ = cover; }
  void set_direction_switch(switch_::Switch *direction) { this->direction_switch_ = direction; }

  void setup() override;
  void loop() override;
  void dump_config() override;
  // Early, so the relays are released as soon as possible after a reset.
  float get_setup_priority() const override { return setup_priority::HARDWARE; }

  void request_fan(bool power, int speed);
  void request_cover(bool open);
  void request_direction(bool exhaust);

  /// The fan lost its supply: forget what it was doing and assume its power-on state. Presses nothing.
  void assume_power_on_state();

 protected:
  void press_(GPIOPin *pin, GPIOPin *second_pin, uint32_t press_ms, uint32_t gap_ms);
  void release_();
  void press_next_();
  void save_();
  void publish_();
  void on_fan_supply_(bool powered);
  bool accept_command_();

  GPIOPin *power_pin_{nullptr};
  GPIOPin *up_pin_{nullptr};
  GPIOPin *down_pin_{nullptr};
  GPIOPin *direction_pin_{nullptr};
  binary_sensor::BinarySensor *fan_supply_{nullptr};
  fan::Fan *fan_{nullptr};
  switch_::Switch *cover_switch_{nullptr};
  switch_::Switch *direction_switch_{nullptr};

  FanState actual_;
  FanState target_;
  ESPPreferenceObject preference_;
  uint32_t preference_key_;
  uint32_t wait_start_{0};
  uint32_t wait_ms_{0};
  uint32_t gap_ms_{0};
  bool pressing_{false};
  bool fan_powered_{true};
  bool shares_power_with_fan_{true};
};

class MaxxFanFan : public fan::Fan, public Parented<MaxxFan> {
 public:
  fan::FanTraits get_traits() override { return fan::FanTraits(false, true, false, 10); }

 protected:
  void control(const fan::FanCall &call) override;
};

class CoverSwitch : public switch_::Switch, public Parented<MaxxFan> {
 protected:
  void write_state(bool state) override { this->parent_->request_cover(state); }
};

class DirectionSwitch : public switch_::Switch, public Parented<MaxxFan> {
 protected:
  void write_state(bool state) override { this->parent_->request_direction(state); }
};

}  // namespace maxxfan
}  // namespace esphome
