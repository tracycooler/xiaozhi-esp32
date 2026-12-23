#ifndef QMI8658_H
#define QMI8658_H

#include <driver/i2c_master.h>
#include <cstdint>

class Qmi8658 {
public:
    Qmi8658() = default;
    ~Qmi8658();

    bool Begin(i2c_master_bus_handle_t bus);
    bool ReadAccelG(float& ax, float& ay, float& az);
    bool ready() const { return ready_; }
    uint8_t address() const { return address_; }

private:
    bool Probe(uint8_t address);
    bool WriteReg(uint8_t reg, uint8_t value);
    bool ReadRegs(uint8_t reg, uint8_t* buffer, size_t length);

    i2c_master_bus_handle_t bus_ = nullptr;
    i2c_master_dev_handle_t device_ = nullptr;
    uint8_t address_ = 0;
    bool ready_ = false;
    float lsb_per_g_ = 4096.0f;
};

#endif  // QMI8658_H
