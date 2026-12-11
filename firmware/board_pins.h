#pragma once

#include <stdint.h>

namespace board_pins {

enum class Bank : uint8_t { A, B };

struct ChildPort {
    uint8_t buttonGpio;
    Bank bank;
    uint8_t bit;
};

// J1 through J12, in connector order. U1 (LED) and U2 (DET) use the same bank and bit.
constexpr ChildPort CHILD_PORTS[] = {
    {32, Bank::A, 5},
    {33, Bank::A, 4},
    {25, Bank::A, 3},
    {23, Bank::A, 2},
    {19, Bank::A, 1},
    {18, Bank::A, 0},
    {26, Bank::B, 0},
    {27, Bank::B, 1},
    {14, Bank::B, 2},
    {17, Bank::B, 3},
    {16, Bank::B, 4},
    { 4, Bank::B, 5},
};

constexpr uint8_t CHILD_COUNT = sizeof(CHILD_PORTS) / sizeof(CHILD_PORTS[0]);

constexpr uint16_t expanderBit(uint8_t index) {
    const auto& port = CHILD_PORTS[index];
    return 1U << (port.bit + (port.bank == Bank::B ? 8 : 0));
}

constexpr uint8_t I2C_SDA = 21;
constexpr uint8_t I2C_SCL = 22;
constexpr uint8_t CORRECT_BUTTON = 5;
constexpr uint8_t WRONG_BUTTON = 15;
constexpr uint8_t ESP_TX_TO_DFPLAYER = 13;
constexpr uint8_t ESP_RX_FROM_DFPLAYER = 35;

}  // namespace board_pins
