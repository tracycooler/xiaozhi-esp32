#include "qmi8658.h"

#include "config.h"

#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#define TAG "Qmi8658"

namespace {
constexpr uint8_t kRegWhoAmI = 0x00;
constexpr uint8_t kRegCtrl1 = 0x02;
constexpr uint8_t kRegCtrl2 = 0x03;
constexpr uint8_t kRegCtrl7 = 0x08;
constexpr uint8_t kRegReset = 0x60;
constexpr uint8_t kRegAxL = 0x35;
constexpr uint8_t kWhoAmI = 0x05;
}  // namespace

Qmi8658::~Qmi8658() {
    if (device_ != nullptr) {
        i2c_master_bus_rm_device(device_);
        device_ = nullptr;
    }
}

bool Qmi8658::Begin(i2c_master_bus_handle_t bus) {
    bus_ = bus;
    if (Probe(IMU_QMI8658_ADDR_PRIMARY) || Probe(IMU_QMI8658_ADDR_SECONDARY)) {
        ESP_LOGI(TAG, "QMI8658 ready at 0x%02X", address_);
        ready_ = true;
        return true;
    }
    ESP_LOGW(TAG, "QMI8658 not found; shake detection disabled");
    ready_ = false;
    return false;
}

bool Qmi8658::Probe(uint8_t address) {
    if (device_ != nullptr) {
        i2c_master_bus_rm_device(device_);
        device_ = nullptr;
    }

    i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = address,
        .scl_speed_hz = 400 * 1000,
        .scl_wait_us = 0,
        .flags =
            {
                .disable_ack_check = 0,
            },
    };
    if (i2c_master_bus_add_device(bus_, &cfg, &device_) != ESP_OK) {
        device_ = nullptr;
        return false;
    }

    address_ = address;
    uint8_t who = 0;
    if (!ReadRegs(kRegWhoAmI, &who, 1) || who != kWhoAmI) {
        ESP_LOGW(TAG, "Probe 0x%02X failed, WHO_AM_I=0x%02X", address, who);
        return false;
    }

    if (!WriteReg(kRegReset, 0xB0)) {
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(20));
    // Address auto-increment, accel ±8g @ 250 Hz, enable accelerometer only.
    if (!WriteReg(kRegCtrl1, 0x40) || !WriteReg(kRegCtrl2, 0x25) || !WriteReg(kRegCtrl7, 0x01)) {
        return false;
    }
    lsb_per_g_ = 4096.0f;
    return true;
}

bool Qmi8658::ReadAccelG(float& ax, float& ay, float& az) {
    if (!ready_) {
        return false;
    }
    uint8_t raw[6] = {};
    if (!ReadRegs(kRegAxL, raw, sizeof(raw))) {
        return false;
    }
    auto decode = [](uint8_t lo, uint8_t hi) -> int16_t {
        return static_cast<int16_t>(static_cast<uint16_t>(lo) | (static_cast<uint16_t>(hi) << 8));
    };
    ax = decode(raw[0], raw[1]) / lsb_per_g_;
    ay = decode(raw[2], raw[3]) / lsb_per_g_;
    az = decode(raw[4], raw[5]) / lsb_per_g_;
    return true;
}

bool Qmi8658::WriteReg(uint8_t reg, uint8_t value) {
    uint8_t buffer[2] = {reg, value};
    return device_ != nullptr && i2c_master_transmit(device_, buffer, 2, 100) == ESP_OK;
}

bool Qmi8658::ReadRegs(uint8_t reg, uint8_t* buffer, size_t length) {
    return device_ != nullptr &&
           i2c_master_transmit_receive(device_, &reg, 1, buffer, length, 100) == ESP_OK;
}
