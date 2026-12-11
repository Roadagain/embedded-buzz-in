#include <Arduino.h>
#include <Adafruit_I2CDevice.h>
#include <Wire.h>

#include "led_outputs.h"
#include "board_pins.h"

namespace led_outputs {
namespace {

constexpr uint8_t ADDRESS = 0x20;
// MCP23017のBANK=0のレジスタ。BusIOが返す転送結果で通信エラーを検出する。
constexpr uint8_t IODIRA = 0x00;
constexpr uint8_t IODIRB = 0x01;
constexpr uint8_t GPINTENA = 0x04;
constexpr uint8_t GPINTENB = 0x05;
constexpr uint8_t IOCON = 0x0A;
constexpr uint8_t GPPUA = 0x0C;
constexpr uint8_t GPPUB = 0x0D;
constexpr uint8_t OLATA = 0x14;
constexpr uint8_t OLATB = 0x15;

Adafruit_I2CDevice device(ADDRESS, &Wire);

bool writeRegister(uint8_t reg, uint8_t value) {
    const uint8_t data[] = {reg, value};
    return device.write(data, sizeof(data));
}

bool initialized = false;
uint16_t lastOutput = 0;
bool outputKnown = false;

}  // namespace

bool begin() {
    initialized = false;
    outputKnown = false;
    if (!Wire.begin(board_pins::I2C_SDA, board_pins::I2C_SCL)) {
        return false;
    }
    Wire.setTimeOut(10);
    if (!device.begin()) return false;
    // ESP32だけの再起動でもBANK=0へ戻す。0x05はBANK=1ならIOCON、
    // BANK=0ならGPINTENBなので、どちらでも出力ラッチを変更しない。
    if (!writeRegister(0x05, 0) || !writeRegister(IOCON, 0) ||
        !writeRegister(GPINTENA, 0) || !writeRegister(GPINTENB, 0) ||
        !writeRegister(GPPUA, 0) || !writeRegister(GPPUB, 0) ||
        !writeRegister(OLATA, 0) || !writeRegister(OLATB, 0) ||
        // DS20001952Dに従い、出力専用のGPA7/GPB7もLOW出力にする。
        !writeRegister(IODIRA, 0x40) || !writeRegister(IODIRB, 0x40)) {
        return false;
    }
    lastOutput = 0;
    outputKnown = true;
    initialized = true;
    return true;
}

bool set(uint16_t output) {
    if (!initialized) {
        return false;
    }
    if (outputKnown && output == lastOutput) {
        return true;
    }
    if (!writeRegister(OLATA, output & 0xFF) || !writeRegister(OLATB, output >> 8)) {
        // 書き込みが失敗してもラッチが書き換わった可能性があるため、旧状態に戻す場合も再送する。
        outputKnown = false;
        return false;
    }
    lastOutput = output;
    outputKnown = true;
    return true;
}

}  // namespace led_outputs
