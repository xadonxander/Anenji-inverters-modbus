#pragma once

#include <array>
#include "esphome/components/button/button.h"
#include "esphome/components/datetime/time_entity.h"
#include "esphome/components/select/select.h"
#include "esphome/components/number/number.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/core/preferences.h"
#include <string>
#include <vector>
#include "esphome/core/component.h"
#include "esphome/core/log.h"
#include "esphome/components/uart/uart.h"
#include "esphome/components/output/binary_output.h"

namespace esphome {
namespace anenji {

class AnenjiManager;
class InverterRestart : public button::Button {
 public:
  void configure(AnenjiManager *m,uint8_t s) { manager_=m; slot_=s; }
 protected:
  void press_action() override;
  AnenjiManager *manager_{nullptr};
  uint8_t slot_{0};
};
class EcoSwitch : public switch_::Switch {
 public:
  void configure(AnenjiManager *manager, uint8_t slot) { manager_=manager; slot_=slot; }
 protected:
  void write_state(bool state) override;
  AnenjiManager *manager_{nullptr};
  uint8_t slot_{0};
};

class SettingNumber : public number::Number {
 public:
  void configure(AnenjiManager *manager, uint8_t slot, uint8_t index) { manager_=manager; slot_=slot; index_=index; }
 protected:
  void control(float value) override;
  AnenjiManager *manager_{nullptr};
  uint8_t slot_{0}, index_{0};
};
class SettingSelect : public select::Select {
 public:
  void configure(AnenjiManager *m,uint8_t s,uint8_t i) { manager_=m; slot_=s; index_=i; }
 protected:
  void control(const std::string &value) override;
  AnenjiManager *manager_{nullptr}; uint8_t slot_{0},index_{0};
};
class SettingTime : public datetime::TimeEntity {
 public:
  void configure(AnenjiManager *m,uint8_t s,uint8_t i) { manager_=m; slot_=s; index_=i; }
  void publish_time(uint8_t h,uint8_t m) { hour_=h; minute_=m; second_=0; publish_state(); }
 protected:
  void control(const datetime::TimeCall &call) override;
  AnenjiManager *manager_{nullptr}; uint8_t slot_{0},index_{0};
};
class SettingSwitch : public switch_::Switch {
 public:
  void configure(AnenjiManager *m,uint8_t s,uint8_t i) { manager_=m; slot_=s; index_=i; }
 protected:
  void write_state(bool value) override;
  AnenjiManager *manager_{nullptr}; uint8_t slot_{0},index_{0};
};
class AnenjiManager : public PollingComponent, public uart::UARTDevice {
 public:
  void set_direction_output(output::BinaryOutput *out) { direction_ = out; }
  void set_scan_start(uint8_t value) { scan_start_ = value; }
  void set_scan_end(uint8_t value) { scan_end_ = value; }
  void set_max_inverters(uint8_t value) { max_inverters_ = value; }
  void set_poll_ms(uint32_t value) { poll_ms_ = value; }
  void set_metric(uint8_t slot, uint8_t metric, sensor::Sensor *s) { metrics_[slot][metric] = s; }
  void set_serial_sensor(uint8_t slot, text_sensor::TextSensor *s) { serial_sensors_[slot] = s; }
  void set_address_sensor(uint8_t slot, sensor::Sensor *s) { address_sensors_[slot] = s; }
  void set_system_sensor(uint8_t index, sensor::Sensor *s) { system_[index] = s; }
  void set_eco(uint8_t slot, EcoSwitch *s) { eco_[slot]=s; }
  void request_restart(uint8_t slot);
  void request_eco(uint8_t slot, bool state);
  void request_number(uint8_t slot, uint8_t index, float value);
  void set_setting_number(uint8_t slot, uint8_t index, SettingNumber *n) { numbers_[slot][index]=n; }
  void set_setting_select(uint8_t s,uint8_t i,SettingSelect *v) { selects_[s][i]=v; }
  void set_setting_switch(uint8_t s,uint8_t i,SettingSwitch *v) { switches_[s][i]=v; }
  void request_select(uint8_t s,uint8_t i,const std::string &v);
  void request_switch(uint8_t s,uint8_t i,bool v);
  void request_time(uint8_t s,uint8_t i,uint8_t h,uint8_t m);
  void set_schedule(uint8_t s,uint8_t i,SettingTime *v) { schedules_[s][i]=v; }
  void setup() override;
  void loop() override;
  void update() override;
  void dump_config() override;

 protected:
  struct Inverter {
    std::string serial;
    uint8_t address{0};
    float battery_voltage{NAN};
    uint32_t last_seen{0};
    uint8_t slot{255};
  };
  enum class Phase : uint8_t { IDLE, WAIT_PROBE, SERIAL_GAP, WAIT_SERIAL, WAIT_VOLTAGE, ECO_ID, ECO_WRITE, ECO_VERIFY };
  EcoSwitch *eco_[6]{};
  uint8_t eco_slot_{255}, eco_stage_{0};
  uint16_t write_reg_{41005}, write_value_{0};
  SettingNumber *numbers_[6][28]{};
  SettingTime *schedules_[6][8]{};
  bool schedule_valid_[6][8]{};
  SettingSelect *selects_[6][11]{};
  SettingSwitch *switches_[6][8]{};
  bool select_valid_[6][11]{}, switch_valid_[6][8]{};
  void queue_setting_(uint8_t slot,uint16_t reg,uint16_t raw);
  void publish_setting_(uint8_t slot, uint16_t reg, uint16_t raw);
  void send_eco_write_();
  struct Binding { char serial[51]; };
  std::array<Binding, 6> bindings_{};
  std::array<ESPPreferenceObject, 6> prefs_{};
  sensor::Sensor *metrics_[6][97]{};
  text_sensor::TextSensor *serial_sensors_[6]{};
  sensor::Sensor *address_sensors_[6]{};
  sensor::Sensor *system_[7]{};
  void publish_system_();
  uint8_t block_{0}, active_slot_{255};
  uint8_t bind_(const std::string &serial);
  void invalidate_(uint8_t slot, uint8_t block);
  static constexpr uint16_t SERIAL_REG = 51014;
  static constexpr uint8_t SERIAL_COUNT = 25;
  static constexpr uint16_t VOLTAGE_REG = 30000;
  static constexpr uint32_t RESPONSE_TIMEOUT_MS = 350;
  output::BinaryOutput *direction_{nullptr};
  std::vector<Inverter> devices_;
  std::vector<uint8_t> rx_;
  Phase phase_{Phase::IDLE};
  uint8_t scan_start_{1}, scan_end_{6}, max_inverters_{6}, next_scan_{1};
  uint8_t active_address_{0};
  uint32_t poll_ms_{5000}, request_started_{0}, last_cycle_{0}, last_discovery_{0};
  bool discovering_{true};
  size_t poll_index_{0};
  std::string pending_serial_;
  uint8_t scan_retries_{0};
  uint32_t serial_ready_at_{0};
  uint32_t last_bus_activity_{0};
  uint8_t expected_bytes_{0};

  static uint16_t crc16_(const uint8_t *data, size_t size);
  void send_read_(uint8_t address, uint16_t reg, uint16_t count, Phase next);
  void complete_request_(bool success);
  void process_frame_();
  void start_next_();
};

}  // namespace anenji
}  // namespace esphome
