#include "maxxfan.h"

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

#ifdef USE_ESP32
#include <esp_system.h>
#endif

namespace esphome {
namespace maxxfan {

static const char *const TAG = "maxxfan";

static const uint32_t PRESS_MS = 100;
static const uint32_t COVER_PRESS_MS = 200;
static const uint32_t GAP_MS = 100;
// Allowances for the fan to be ready for the next press. Estimates, not measured on a fan.
static const uint32_t POWER_GAP_MS = 1000;
static const uint32_t SUPPLY_GAP_MS = 2000;

/// True if the ESP32 itself lost power, false if it only rebooted (update, crash, watchdog, restart button).
static bool lost_power() {
#ifdef USE_ESP32
  const esp_reset_reason_t reason = esp_reset_reason();
  return reason == ESP_RST_POWERON || reason == ESP_RST_BROWNOUT;
#else
  return true;
#endif
}

void MaxxFan::setup() {
  for (auto *pin : {this->power_pin_, this->up_pin_, this->down_pin_, this->direction_pin_}) {
    pin->setup();
    pin->digital_write(false);
  }

  this->preference_ = global_preferences->make_preference<FanState>(this->preference_key_);
  FanState saved;
  const bool fan_lost_power = this->shares_power_with_fan_ && lost_power();
  if (!fan_lost_power && this->preference_.load(&saved)) {
    this->actual_ = saved;
    this->actual_.speed = clamp<uint8_t>(saved.speed, 1, 10);
  }
  this->target_ = this->actual_;
  this->save_();
  this->publish_();

  if (this->fan_supply_ != nullptr)
    this->fan_supply_->add_on_state_callback([this](bool powered) { this->on_fan_supply_(powered); });
}

void MaxxFan::loop() {
  if (millis() - this->wait_start_ < this->wait_ms_)
    return;
  if (this->pressing_) {
    this->release_();
    this->wait_start_ = millis();
    this->wait_ms_ = this->gap_ms_;
    return;
  }
  this->wait_ms_ = 0;
  this->press_next_();
}

void MaxxFan::press_next_() {
  if (this->target_.power != this->actual_.power) {
    this->press_(this->power_pin_, nullptr, PRESS_MS, POWER_GAP_MS);
    this->actual_.power = this->target_.power;
    // The fan opens its cover when it turns on and closes it when it turns off.
    this->actual_.cover_open = this->actual_.power;
  } else if (this->actual_.power && this->target_.speed > this->actual_.speed) {
    this->press_(this->up_pin_, nullptr, PRESS_MS, GAP_MS);
    this->actual_.speed++;
  } else if (this->actual_.power && this->target_.speed < this->actual_.speed) {
    this->press_(this->down_pin_, nullptr, PRESS_MS, GAP_MS);
    this->actual_.speed--;
  } else if (this->actual_.power && this->target_.exhaust != this->actual_.exhaust) {
    this->press_(this->direction_pin_, nullptr, PRESS_MS, GAP_MS);
    this->actual_.exhaust = this->target_.exhaust;
  } else if (this->target_.cover_open != this->actual_.cover_open) {
    this->press_(this->up_pin_, this->down_pin_, COVER_PRESS_MS, GAP_MS);
    this->actual_.cover_open = this->target_.cover_open;
  } else {
    return;
  }
  // Saved right away: a power cut between two presses must not lose the count.
  this->save_();
}

void MaxxFan::press_(GPIOPin *pin, GPIOPin *second_pin, uint32_t press_ms, uint32_t gap_ms) {
  pin->digital_write(true);
  if (second_pin != nullptr)
    second_pin->digital_write(true);
  this->pressing_ = true;
  this->wait_start_ = millis();
  this->wait_ms_ = press_ms;
  this->gap_ms_ = gap_ms;
}

void MaxxFan::release_() {
  for (auto *pin : {this->power_pin_, this->up_pin_, this->down_pin_, this->direction_pin_})
    pin->digital_write(false);
  this->pressing_ = false;
}

void MaxxFan::save_() {
  this->preference_.save(&this->actual_);
  global_preferences->sync();
}

void MaxxFan::publish_() {
  if (this->fan_ != nullptr) {
    this->fan_->state = this->target_.power;
    this->fan_->speed = this->target_.speed;
    this->fan_->publish_state();
  }
  if (this->cover_switch_ != nullptr)
    this->cover_switch_->publish_state(this->target_.cover_open);
  if (this->direction_switch_ != nullptr)
    this->direction_switch_->publish_state(this->target_.exhaust);
}

bool MaxxFan::accept_command_() {
  if (this->fan_powered_)
    return true;
  ESP_LOGW(TAG, "Ignoring command: the fan has no power");
  this->publish_();
  return false;
}

void MaxxFan::request_fan(bool power, int speed) {
  if (!this->accept_command_())
    return;
  if (power != this->target_.power)
    this->target_.cover_open = power;
  this->target_.power = power;
  this->target_.speed = clamp(speed, 1, 10);
  this->publish_();
}

void MaxxFan::request_cover(bool open) {
  if (!this->accept_command_())
    return;
  this->target_.cover_open = open;
  this->publish_();
}

void MaxxFan::request_direction(bool exhaust) {
  if (!this->accept_command_())
    return;
  this->target_.exhaust = exhaust;
  this->publish_();
}

void MaxxFan::assume_power_on_state() {
  ESP_LOGI(TAG, "Assuming the fan is in its power-on state");
  this->release_();
  this->actual_ = FanState();
  this->target_ = this->actual_;
  this->save_();
  this->publish_();
}

void MaxxFan::on_fan_supply_(bool powered) {
  if (powered == this->fan_powered_)
    return;
  this->fan_powered_ = powered;
  if (powered) {
    this->wait_start_ = millis();
    this->wait_ms_ = SUPPLY_GAP_MS;
  } else {
    this->assume_power_on_state();
  }
}

void MaxxFan::dump_config() {
  ESP_LOGCONFIG(TAG, "MaxxFan:");
  LOG_PIN("  Power Pin: ", this->power_pin_);
  LOG_PIN("  Up Pin: ", this->up_pin_);
  LOG_PIN("  Down Pin: ", this->down_pin_);
  LOG_PIN("  Direction Pin: ", this->direction_pin_);
  ESP_LOGCONFIG(TAG, "  Shares power with fan: %s", YESNO(this->shares_power_with_fan_));
  LOG_BINARY_SENSOR("  ", "Fan Supply", this->fan_supply_);
  ESP_LOGCONFIG(TAG, "  Fan: %s, speed %u, %s, cover %s", ONOFF(this->actual_.power), this->actual_.speed,
                this->actual_.exhaust ? "exhaust" : "intake", this->actual_.cover_open ? "open" : "closed");
}

void MaxxFanFan::control(const fan::FanCall &call) {
  this->parent_->request_fan(call.get_state().value_or(this->state), call.get_speed().value_or(this->speed));
}

}  // namespace maxxfan
}  // namespace esphome
