#include "anenji.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include "esphome/core/hal.h"

namespace esphome {
namespace anenji {

static const char *const TAG = "anenji";
namespace {
struct Writable { uint16_t reg; int16_t min, max; uint16_t scale; };
constexpr Writable WRITABLE[] = {{41007,0,80,10},{41008,0,80,10},{41009,0,60,10},{41013,2,15,10},{41115,0,100,1},{41116,0,100,1},{41117,0,100,1},{41118,0,100,1},{41119,10,100,1},{41101,18,60,10},{41102,18,60,10},{41103,18,70,10},{41104,5,900,1},{41105,18,60,10},{41106,18,60,10},{41107,18,60,10},{41108,18,60,10},{41109,18,60,10},{41110,18,60,10},{41111,0,120,1},{41112,0,60,10},{41079,0,1000,1},{41080,18,60,10},{41081,0,100,1},{41023,0,3600,1},{41078,-500,500,1},{41114,0,60,1},{41138,0,350,10}};
struct Choice { uint16_t reg; uint8_t count; const char *labels[15]; uint16_t values[15]; };
constexpr Choice CHOICES[] = {{41000,4,{"PV","Grid","Battery","Hybrid"},{0,1,2,3}},{41006,4,{"Solar priority","Grid priority","Solar and grid","Solar only"},{0,1,2,3}},{41003,3,{"UPS","APL","Generator"},{0,1,2}},{41001,4,{"100 V","105 V","110 V","120 V"},{1000,1050,1100,1200}},{41002,2,{"50 Hz","60 Hz"},{5000,6000}},{41113,3,{"Disabled","RS485","CAN"},{0,1,2}},{41004,8,{"Single","Parallel","2P0","2P1","2P2","3P1","3P2","3P3"},{0,1,2,3,4,5,6,7}},{41100,15,{"User defined","SLD","FLD","GEL","L14","L15","L16","L7","L8","L9","N7","N8","N13","N14","L10"},{0,1,2,3,4,5,6,7,8,9,10,11,12,13,14}},{41012,6,{"Backup load","Fixed feed-in","Anti-backflow CT","Wireless meter","Wired meter","Smart outlet"},{0,1,2,3,4,5}},{41027,13,{"None","VDE4105","IEEE1547","CEI021","VDE0126","EN50549","EN50549 SE","EN50549 DK1","EN50549 DK2","SI4777","TOR Z1","EN50549 Poland","EN50549 Czech"},{0,1,2,3,4,5,6,7,8,9,10,11,12}},{41032,3,{"0 degrees","120 degrees","180 degrees"},{0,1,2}}};
constexpr uint16_t SCHEDULE_REGS[]={41121,41122,41123,41124,41128,41129,41130,41131};
constexpr uint16_t SWITCH_REGS[]={41011,41120,41127,41014,41022,41025,41031,41091};
}
void SettingNumber::control(float value) { if (manager_) manager_->request_number(slot_,index_,value); }
void SettingSelect::control(const std::string &v) { if(manager_) manager_->request_select(slot_,index_,v); }
void SettingTime::control(const datetime::TimeCall &call) {
  if (!manager_ || !has_state() || call.get_second().value_or(0)!=0) return;
  manager_->request_time(slot_,index_,call.get_hour().value_or(hour),call.get_minute().value_or(minute));
}
void AnenjiManager::request_time(uint8_t s,uint8_t i,uint8_t h,uint8_t m) {
  if(s<6 && i<8 && schedule_valid_[s][i] && h<24 && m<60)
    queue_setting_(s,SCHEDULE_REGS[i],(uint16_t(h)<<8)|m);
}
void SettingSwitch::write_state(bool v) { if(manager_) manager_->request_switch(slot_,index_,v); }
void InverterRestart::press_action() {
  if(manager_) manager_->request_restart(slot_);
}
void AnenjiManager::request_restart(uint8_t slot) {
  queue_setting_(slot,40001,1);
}
void AnenjiManager::queue_setting_(uint8_t slot,uint16_t reg,uint16_t raw) {
  if(slot>=max_inverters_ || discovering_ || eco_slot_!=255 || std::none_of(devices_.begin(),devices_.end(),[slot](const Inverter &d){return d.slot==slot;})) { ESP_LOGW(TAG,"Setting write rejected: busy or unavailable"); return; }
  write_reg_=reg; write_value_=raw; eco_slot_=slot; eco_stage_=0;
  ESP_LOGI(TAG,"Queued setting slot=%u reg=%u raw=%u",slot,reg,raw);
}
void AnenjiManager::request_select(uint8_t s,uint8_t i,const std::string &v) {
  if(s>=6) return;
  if(s>=6 || i>=sizeof(CHOICES)/sizeof(CHOICES[0]) || !select_valid_[s][i]) return;
  const auto &d=CHOICES[i];
  for(uint8_t j=0;j<d.count;j++) if(v==d.labels[j]) { queue_setting_(s,d.reg,d.values[j]); return; }
}
void AnenjiManager::request_switch(uint8_t s,uint8_t i,bool v) {
  if(s>=6 || i>=sizeof(SWITCH_REGS)/sizeof(SWITCH_REGS[0]) || !switch_valid_[s][i]) return;
  queue_setting_(s,SWITCH_REGS[i],v);
}
void AnenjiManager::publish_setting_(uint8_t slot,uint16_t reg,uint16_t raw) {
  if (slot>=6) return;
  for(size_t i=0;i<8;i++) if(SCHEDULE_REGS[i]==reg && schedules_[slot][i]) {
    unsigned hour=raw>>8, minute=raw&255;
    schedule_valid_[slot][i]=hour<24 && minute<60;
    if(schedule_valid_[slot][i]) {
      schedules_[slot][i]->publish_time(hour,minute);
    }
  }
  for(size_t i=0;i<sizeof(CHOICES)/sizeof(CHOICES[0]);i++) if(CHOICES[i].reg==reg && selects_[slot][i]) {
    select_valid_[slot][i]=false;
    for(uint8_t j=0;j<CHOICES[i].count;j++) if(raw==CHOICES[i].values[j]) { select_valid_[slot][i]=true; selects_[slot][i]->publish_state(CHOICES[i].labels[j]); break; }
  }
  for(size_t i=0;i<sizeof(SWITCH_REGS)/sizeof(SWITCH_REGS[0]);i++) if(SWITCH_REGS[i]==reg && switches_[slot][i]) {
    switch_valid_[slot][i]=raw<=1;
    if(raw<=1) switches_[slot][i]->publish_state(raw==1);
  }
  if (reg==41005 && raw<=1 && eco_[slot]) eco_[slot]->publish_state(raw==1);
  for (size_t i=0;i<sizeof(WRITABLE)/sizeof(WRITABLE[0]);i++)
    if (WRITABLE[i].reg==reg && numbers_[slot][i]) numbers_[slot][i]->publish_state((WRITABLE[i].min<0 ? float(int16_t(raw)) : float(raw))/WRITABLE[i].scale);
}
void AnenjiManager::request_number(uint8_t slot,uint8_t index,float value) {
  if (index>=sizeof(WRITABLE)/sizeof(WRITABLE[0]) || slot>=max_inverters_ || eco_slot_!=255 ||
      std::none_of(devices_.begin(),devices_.end(),[slot](const Inverter &d){return d.slot==slot;})) { ESP_LOGW(TAG,"Number write rejected slot=%u index=%u: busy or unavailable",slot,index); return; }
  const auto &w=WRITABLE[index];
  if (!std::isfinite(value) || value<w.min || value>w.max || std::fabs(value*w.scale-std::round(value*w.scale))>0.01f) { ESP_LOGW(TAG,"Invalid setting %u value %.2f",w.reg,value); return; }
  if (!numbers_[slot][index] || !std::isfinite(numbers_[slot][index]->state)) { ESP_LOGW(TAG,"Setting %u has no valid readback",w.reg); return; }
  queue_setting_(slot,w.reg,uint16_t(std::lround(value*w.scale)));

}


uint16_t AnenjiManager::crc16_(const uint8_t *data, size_t size) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < size; i++) {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; bit++)
      crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
  }
  return crc;
}

namespace {
struct ReadBlock { uint16_t reg; uint8_t count; };
constexpr ReadBlock BLOCKS[] = {{30000,6},{30024,1},{30046,4},{30058,3},{30068,3},{30071,5},{52044,16},{52071,2},{30011,3},{30025,2},{40000,2},{41000,15},{41018,10},{41031,2},{41065,1},{41078,4},{41091,1},{41100,25},{41127,12}};
constexpr size_t BLOCK_COUNT = sizeof(BLOCKS)/sizeof(BLOCKS[0]);
struct Metric { uint8_t block, offset; int16_t divisor; uint8_t words; };
constexpr Metric METRICS[] = {{0,0,10,1},{0,1,-10,1},{0,2,1,1},{1,0,10,1},{2,3,-1,1},{3,0,10,1},{3,1,-10,1},{4,0,-1,1},{5,0,10,1},{5,2,-10,1},{5,3,-10,1},{5,4,-10,1},{6,0,10,1},{6,2,10,1},{6,10,10,2},{6,12,10,2},{7,0,10,2},{0,3,1,1},{0,4,-10,1},{0,5,-10,1},{2,0,-1,1},{2,1,-1,1},{2,2,1,1},{3,2,100,1},{6,1,10,1},{6,3,10,1},{6,4,10,1},{6,6,10,2},{6,8,10,2},{6,14,10,1},{6,15,10,1},{8,0,10,1},{8,1,10,1},{8,2,1,1},{9,0,-10,1},{9,1,100,1},{10,0,1,1},{10,1,1,1},{11,0,1,1},{11,1,10,1},{11,2,100,1},{11,3,1,1},{11,4,1,1},{11,5,1,1},{11,6,1,1},{11,7,10,1},{11,8,10,1},{11,9,10,1},{11,11,1,1},{11,12,1,1},{11,13,10,1},{11,14,1,1},{12,0,1,1},{12,4,1,1},{12,5,1,1},{12,7,1,1},{12,9,1,1},{13,0,1,1},{13,1,1,1},{14,0,1,1},{15,0,1,1},{15,1,1,1},{15,2,10,1},{15,3,1,1},{16,0,1,1},{17,0,1,1},{17,1,10,1},{17,2,10,1},{17,4,1,1},{17,5,10,1},{17,6,10,1},{17,7,10,1},{17,8,10,1},{17,9,10,1},{17,12,10,1},{17,13,1,1},{17,14,1,1},{17,15,1,1},{17,16,1,1},{17,17,1,1},{17,18,1,1},{17,19,1,1},{17,20,1,1},{17,21,1,1},{17,22,1,1},{17,23,1,1},{17,24,1,1},{18,0,1,1},{18,1,1,1},{18,2,1,1},{18,3,1,1},{18,4,1,1},{18,8,1,1},{18,11,10,1},{17,3,10,1},{17,10,10,1},{17,11,1,1}};
}
uint8_t AnenjiManager::bind_(const std::string &serial) {
  for (uint8_t i=0;i<max_inverters_;i++) if (serial == bindings_[i].serial) return i;
  for (uint8_t i=0;i<max_inverters_;i++) {
    if (bindings_[i].serial[0]) continue;
    if (serial.size() >= sizeof(bindings_[i].serial)) return 255;
    std::memcpy(bindings_[i].serial, serial.c_str(), serial.size()+1);
    if (!prefs_[i].save(&bindings_[i])) {
      bindings_[i].serial[0]=0;
      return 255;
    }
    global_preferences->sync();
    return i;
  }
  return 255;
}
void AnenjiManager::invalidate_(uint8_t slot, uint8_t block) {
  if (slot >= 6) return;
  for(size_t i=0;i<8;i++) if(SCHEDULE_REGS[i]>=BLOCKS[block].reg && SCHEDULE_REGS[i]<BLOCKS[block].reg+BLOCKS[block].count) schedule_valid_[slot][i]=false;
  for(size_t i=0;i<sizeof(WRITABLE)/sizeof(WRITABLE[0]);i++) if(WRITABLE[i].reg>=BLOCKS[block].reg && WRITABLE[i].reg<BLOCKS[block].reg+BLOCKS[block].count && numbers_[slot][i]) numbers_[slot][i]->publish_state(NAN);
  for(size_t i=0;i<sizeof(CHOICES)/sizeof(CHOICES[0]);i++) if(CHOICES[i].reg>=BLOCKS[block].reg && CHOICES[i].reg<BLOCKS[block].reg+BLOCKS[block].count) select_valid_[slot][i]=false;
  for(size_t i=0;i<sizeof(SWITCH_REGS)/sizeof(SWITCH_REGS[0]);i++) if(SWITCH_REGS[i]>=BLOCKS[block].reg && SWITCH_REGS[i]<BLOCKS[block].reg+BLOCKS[block].count) switch_valid_[slot][i]=false;
  for (size_t i=0;i<sizeof(METRICS)/sizeof(METRICS[0]);i++)
    if (METRICS[i].block == block && metrics_[slot][i] && !std::isnan(metrics_[slot][i]->state)) metrics_[slot][i]->publish_state(NAN);
}
void AnenjiManager::publish_system_() {
  size_t bound=0;
  for (uint8_t i=0;i<max_inverters_;i++) if (bindings_[i].serial[0]) ++bound;
  if (system_[0]) system_[0]->publish_state(devices_.size());
  if (system_[1]) system_[1]->publish_state(bound);
  const uint8_t indices[]={1,4,7,12,13};
  for (uint8_t j=0;j<5;j++) {
    float sum=0;
    bool valid=bound>0 && devices_.size()==bound;
    for (const auto &d:devices_) {
      auto *s=metrics_[d.slot][indices[j]];
      if (!s || !std::isfinite(s->state)) { valid=false; break; }
      sum+=s->state;
    }
    if (system_[j+2]) system_[j+2]->publish_state(valid ? sum : NAN);
  }
}
void AnenjiManager::setup() {
  for (uint8_t i=0;i<max_inverters_;i++) {
    prefs_[i]=global_preferences->make_preference<Binding>(0xA6E10000UL+i);
    prefs_[i].load(&bindings_[i]);
    bindings_[i].serial[50]=0;
    if (serial_sensors_[i] && bindings_[i].serial[0]) serial_sensors_[i]->publish_state(bindings_[i].serial);
  }
  if (direction_ != nullptr) direction_->turn_off();
  next_scan_ = scan_start_;
  last_bus_activity_ = millis();
  discovering_ = true;
  last_cycle_ = millis() - poll_ms_;
  ESP_LOGI(TAG, "Starting ANENJI serial discovery on addresses %u-%u", scan_start_, scan_end_);
}

void AnenjiManager::dump_config() {
  ESP_LOGCONFIG(TAG, "ANENJI RS485 manager (serial-verified configuration writes)");
  ESP_LOGCONFIG(TAG, "  Discovery: %u-%u, maximum %u", scan_start_, scan_end_, max_inverters_);
  ESP_LOGCONFIG(TAG, "  Poll interval: %u ms", poll_ms_);
  LOG_UPDATE_INTERVAL(this);
}

void AnenjiManager::send_read_(uint8_t address, uint16_t reg, uint16_t count, Phase next) {
  uint8_t request[8] = {address, 0x03, uint8_t(reg >> 8), uint8_t(reg), uint8_t(count >> 8), uint8_t(count), 0, 0};
  uint16_t crc = crc16_(request, 6);
  request[6] = uint8_t(crc);
  request[7] = uint8_t(crc >> 8);
  while (available()) read();
  rx_.clear();
  if (direction_ != nullptr) direction_->turn_on();
  delayMicroseconds(2000);
  write_array(request, sizeof(request));
  flush();
  delayMicroseconds(175);
  if (direction_ != nullptr) direction_->turn_off();
  active_address_ = address;
  expected_bytes_ = uint8_t(count * 2);
  phase_ = next;
  request_started_ = millis();
}

void EcoSwitch::write_state(bool state) { if (manager_) manager_->request_eco(slot_, state); }
void AnenjiManager::request_eco(uint8_t slot, bool state) {
  if (slot >= max_inverters_ || eco_slot_ != 255 || discovering_ ||
      std::none_of(devices_.begin(), devices_.end(), [slot](const Inverter &d){return d.slot==slot;})) {
    ESP_LOGW(TAG, "Eco write rejected: busy or inverter unavailable"); return;
  }
  eco_slot_=slot; write_reg_=41005; write_value_=state; eco_stage_=0;
}
void AnenjiManager::send_eco_write_() {
  ESP_LOGI(TAG,"TX FC06 address=%u register=%u raw=%u",active_address_,write_reg_,write_value_);
  uint8_t request[8]={active_address_,6,uint8_t(write_reg_>>8),uint8_t(write_reg_),uint8_t(write_value_>>8),uint8_t(write_value_),0,0};
  auto crc=crc16_(request,6); request[6]=uint8_t(crc); request[7]=uint8_t(crc>>8);
  while (available()) read();
  rx_.clear();
  if (direction_) direction_->turn_on();
  delayMicroseconds(2000); write_array(request,8); flush(); delayMicroseconds(175);
  if (direction_) direction_->turn_off();
  phase_=Phase::ECO_WRITE; request_started_=millis();
}
void AnenjiManager::complete_request_(bool success) {
  if (phase_==Phase::ECO_ID || phase_==Phase::ECO_WRITE || phase_==Phase::ECO_VERIFY) {
    if (!success) ESP_LOGW(TAG,"Setting transaction failed register=%u phase=%u",write_reg_,unsigned(phase_));
    if (!success || phase_==Phase::ECO_VERIFY) { eco_slot_=255; eco_stage_=0; }
  }
  if (!success && (phase_ == Phase::WAIT_SERIAL || phase_ == Phase::WAIT_PROBE))
    ESP_LOGW(TAG, "Serial discovery failed at address %u (received %u bytes)", active_address_, unsigned(rx_.size()));
  if (!success && phase_ == Phase::WAIT_VOLTAGE) invalidate_(active_slot_, block_ == 0 ? BLOCK_COUNT-1 : block_-1);
  if (phase_ == Phase::WAIT_VOLTAGE && block_ == 0 && poll_index_ >= devices_.size()) publish_system_();
  phase_ = Phase::IDLE;
  last_bus_activity_ = millis();
  rx_.clear();
}

void AnenjiManager::process_frame_() {
  if (phase_==Phase::ECO_WRITE) {
    for (size_t i=0;i+5<=rx_.size();i++) {
      const auto *p=rx_.data()+i;
      if (p[0]==active_address_ && p[1]==0x86 && crc16_(p,3)==(uint16_t(p[3])|(uint16_t(p[4])<<8))) {
        ESP_LOGW(TAG,"FC06 rejected address=%u register=%u exception=0x%02X",active_address_,write_reg_,p[2]);
        complete_request_(false); return;
      }
    }
    for (size_t i=0;i+8<=rx_.size();i++) {
      const auto *p=rx_.data()+i;
      if (p[0]==active_address_ && p[1]==6 && p[2]==uint8_t(write_reg_>>8) && p[3]==uint8_t(write_reg_) && p[4]==uint8_t(write_value_>>8) && p[5]==uint8_t(write_value_) && crc16_(p,6)==(uint16_t(p[6])|(uint16_t(p[7])<<8))) {
        ESP_LOGI(TAG,"FC06 acknowledged register=%u",write_reg_);
        if(write_reg_==40001) {
          ESP_LOGI(TAG,"Inverter restart command acknowledged; reboot not yet verified");
          eco_slot_=255; eco_stage_=0; complete_request_(true); return;
        }
        eco_stage_=2; complete_request_(true); return;
      }
    }
    return;
  }
  const size_t expected = size_t(expected_bytes_) + 5;
  // Search for the complete CRC-valid response; do not abort on stray bytes.
  size_t offset = 0;
  bool matched = false;
  for (; offset + expected <= rx_.size(); ++offset) {
    const auto *p = rx_.data() + offset;
    if (p[0] != active_address_ || p[1] != 0x03 || p[2] != expected_bytes_) continue;
    const uint16_t crc = uint16_t(p[expected-2]) | (uint16_t(p[expected-1]) << 8);
    if (crc16_(p, expected-2) == crc) { matched = true; break; }
  }
  if (!matched) {
    for (size_t i=0; i+5<=rx_.size(); ++i) {
      const auto *p=rx_.data()+i;
      if (p[0]==active_address_ && p[1]==0x83 && crc16_(p,3)==(uint16_t(p[3])|(uint16_t(p[4])<<8))) {
        ESP_LOGW(TAG, "Modbus exception address=%u code=0x%02X", active_address_, p[2]);
        complete_request_(false);
        return;
      }
    }
    return;
  }
  if (offset) {
    ESP_LOGW(TAG, "Discarding %u unrelated RX bytes before valid response", unsigned(offset));
    rx_.erase(rx_.begin(), rx_.begin() + offset);
  }
  if (phase_==Phase::ECO_ID) {
    std::string serial;
    for (size_t i=3;i<3+SERIAL_COUNT*2;i++) if (rx_[i]>=32 && rx_[i]<=126) serial.push_back(char(rx_[i]));
    while (!serial.empty() && serial.back()==' ') serial.pop_back();
    bool ok=eco_slot_<6 && serial==bindings_[eco_slot_].serial;
    ESP_LOGI(TAG,"Write identity check address=%u serial=%s match=%u",active_address_,serial.c_str(),unsigned(ok));
    if (ok) eco_stage_=1;
    complete_request_(ok); return;
  }
  if (phase_==Phase::ECO_VERIFY) {
    uint16_t raw=(uint16_t(rx_[3])<<8)|rx_[4];
    publish_setting_(eco_slot_,write_reg_,raw);
    ESP_LOGI(TAG,"Setting %u readback %u requested %u",write_reg_,raw,write_value_);
    complete_request_(raw==write_value_); return;
  }
  if (phase_ == Phase::WAIT_PROBE && rx_[2] == 2) {
    const float volts = float((uint16_t(rx_[3]) << 8) | rx_[4]) / 10.0f;
    ESP_LOGI(TAG, "Address %u responds: battery=%.1f V; requesting serial", active_address_, volts);
    const uint8_t address = active_address_;
    complete_request_(true);
    // Allow the inverter to finish its previous transaction before the long serial read.
    active_address_ = address;
    serial_ready_at_ = millis() + 25;
    phase_ = Phase::SERIAL_GAP;
    return;
  } else if (phase_ == Phase::WAIT_SERIAL && rx_[2] == SERIAL_COUNT * 2) {
    std::string serial;
    for (size_t i = 3; i < 3 + SERIAL_COUNT * 2; i++) {
      char c = char(rx_[i]);
      if (c >= 32 && c <= 126) serial.push_back(c);
    }
    ESP_LOGI(TAG, "Address %u serial response: %s", active_address_, serial.c_str());
    while (!serial.empty() && serial.back() == ' ') serial.pop_back();
    if (!serial.empty()) {
      const uint8_t slot = bind_(serial);
      if (slot == 255) { complete_request_(true); return; }
      if (serial_sensors_[slot]) serial_sensors_[slot]->publish_state(serial);
      if (address_sensors_[slot]) address_sensors_[slot]->publish_state(active_address_);
      auto it = std::find_if(devices_.begin(), devices_.end(),
                             [&](const Inverter &d) { return d.serial == serial; });
      if (it == devices_.end() && devices_.size() < max_inverters_) {
        devices_.push_back({serial, active_address_, NAN, millis(), slot});
        ESP_LOGI(TAG, "Discovered inverter serial=%s address=%u", serial.c_str(), active_address_);
      } else if (it != devices_.end()) {
        it->address = active_address_;
        it->last_seen = millis();
      }
    }
  } else if (phase_ == Phase::WAIT_VOLTAGE) {
    const uint8_t completed_block = block_ == 0 ? BLOCK_COUNT-1 : block_-1;
    for (size_t i=0;i<sizeof(METRICS)/sizeof(METRICS[0]);i++) {
      const auto &m=METRICS[i];
      if (m.block != completed_block || active_slot_ >= 6 || !metrics_[active_slot_][i]) continue;
      const size_t pos=3+2*m.offset;
      const uint16_t raw=(uint16_t(rx_[pos])<<8)|rx_[pos+1];
      const uint32_t wide = m.words == 2 ? uint32_t(raw) | (uint32_t((uint16_t(rx_[pos+2])<<8)|rx_[pos+3])<<16) : raw;
      const float value=m.divisor<0 ? float(int16_t(raw)) / -m.divisor : float(wide)/m.divisor;
      metrics_[active_slot_][i]->publish_state(value);
      publish_setting_(active_slot_,BLOCKS[m.block].reg+m.offset,raw);
    }
    float voltage = float((uint16_t(rx_[3]) << 8) | rx_[4]) / 10.0f;
    for (auto &d : devices_) {
      if (d.slot == active_slot_ && completed_block == 0) {
        d.battery_voltage = voltage;
        d.last_seen = millis();
        ESP_LOGD(TAG, "serial=%s battery=%.1f V (address=%u)", d.serial.c_str(), voltage, active_address_);
        break;
      }
    }
  } else {
    ESP_LOGW(TAG, "Unexpected byte count %u from address %u during phase %u", rx_[2], active_address_, unsigned(phase_));
  }
  complete_request_(true);
}

void AnenjiManager::start_next_() {
  const uint32_t now = millis();
  if (!discovering_ && eco_slot_!=255) {
    auto it=std::find_if(devices_.begin(),devices_.end(),[this](const Inverter &d){return d.slot==eco_slot_;});
    if (it==devices_.end()) { eco_slot_=255; return; }
    if (eco_stage_==0) send_read_(it->address,SERIAL_REG,SERIAL_COUNT,Phase::ECO_ID);
    else if (eco_stage_==1) send_eco_write_();
    else send_read_(it->address,write_reg_,1,Phase::ECO_VERIFY);
    return;
  }
  // A rescan must preempt normal polling, even when devices are already known.
  if (!discovering_ && block_ == 0 && poll_index_ >= devices_.size() &&
      now - last_discovery_ >= (devices_.size() < max_inverters_ ? 30000UL : 300000UL)) {
    discovering_ = true;
    next_scan_ = scan_start_;
    devices_.clear();
    block_ = 0;
    ESP_LOGI(TAG, "Starting periodic ANENJI address scan %u-%u", scan_start_, scan_end_);
  }
  if (discovering_) {
    if (next_scan_ <= scan_end_) {
      const uint8_t address = next_scan_++;
      ESP_LOGI(TAG, "PROBE address=%u register=%u", address, VOLTAGE_REG);
      send_read_(address, VOLTAGE_REG, 1, Phase::WAIT_PROBE);
      return;
    }
    discovering_ = false;
    last_discovery_ = now;
    // Avoid a duplicate immediate polling cycle after discovery.
    last_cycle_ = now;
    poll_index_ = devices_.size();
    block_ = 0;
    for (uint8_t i=0;i<max_inverters_;i++) {
      if (bindings_[i].serial[0] && std::none_of(devices_.begin(), devices_.end(), [i](const Inverter &d){return d.slot==i;})) {
        if (address_sensors_[i] && !std::isnan(address_sensors_[i]->state)) address_sensors_[i]->publish_state(NAN);
        for (uint8_t j=0;j<BLOCK_COUNT;j++) invalidate_(i,j);
      }
    }
    if (system_[0]) system_[0]->publish_state(devices_.size());
    size_t bound=0;
    for (uint8_t i=0;i<max_inverters_;i++) if (bindings_[i].serial[0]) ++bound;
    if (system_[1]) system_[1]->publish_state(bound);
    if (devices_.size()!=bound || bound==0)
      for (uint8_t i=2;i<7;i++) if (system_[i]) system_[i]->publish_state(NAN);
    ESP_LOGI(TAG, "Discovery complete: %u serial-identified inverters", unsigned(devices_.size()));
    for (const auto &d : devices_)
      ESP_LOGI(TAG, "  address=%u serial=%s", d.address, d.serial.c_str());
  }
  if (devices_.empty()) return;
  // Start a new polling cycle only when the configured interval has elapsed.
  if (poll_index_ >= devices_.size()) {
    if (now - last_cycle_ < poll_ms_) return;
    poll_index_ = 0;
    last_cycle_ = now;
  }
  const auto &device = devices_[poll_index_];
  active_slot_ = device.slot;
  const auto &read = BLOCKS[block_];
  if (++block_ >= sizeof(BLOCKS)/sizeof(BLOCKS[0])) { block_=0; ++poll_index_; }
  send_read_(device.address, read.reg, read.count, Phase::WAIT_VOLTAGE);
}

void AnenjiManager::loop() {
  if (phase_ == Phase::IDLE || phase_ == Phase::SERIAL_GAP) {
    uint8_t discarded;
    while (available() && read_byte(&discarded)) last_bus_activity_ = millis();
  }
  if (phase_ == Phase::SERIAL_GAP) {
    if (int32_t(millis() - serial_ready_at_) >= 0 && millis() - last_bus_activity_ >= 25) {
      ESP_LOGI(TAG, "Reading serial at address %u after turnaround gap", active_address_);
      send_read_(active_address_, SERIAL_REG, SERIAL_COUNT, Phase::WAIT_SERIAL);
    }
    return;
  }
  if (phase_ != Phase::IDLE) {
    while (available()) {
      uint8_t byte;
      if (read_byte(&byte)) rx_.push_back(byte);
      if (rx_.size() > 256) rx_.erase(rx_.begin(), rx_.begin() + 128);
    }
    if (phase_ != Phase::IDLE) {
      process_frame_();
      if (phase_ != Phase::IDLE && millis() - request_started_ >= RESPONSE_TIMEOUT_MS) {
        ESP_LOGW(TAG, "Modbus timeout address=%u phase=%u bytes=%u", active_address_, unsigned(phase_), unsigned(rx_.size()));
        complete_request_(false);
      }
    }
  }
  // Enforce the original scanner's approximately 70–80ms address spacing.
  if (phase_ == Phase::IDLE && millis() - last_bus_activity_ >= 80) start_next_();
}

void AnenjiManager::update() {
  // Polling is scheduled by the non-blocking loop() state machine.
}

}  // namespace anenji
}  // namespace esphome
