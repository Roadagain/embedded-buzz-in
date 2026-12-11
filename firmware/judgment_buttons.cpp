#include "judgment_buttons.h"
#include "board_pins.h"

#include <Arduino.h>

namespace judgment_buttons {
namespace {
constexpr uint8_t PINS[] = {board_pins::CORRECT_BUTTON, board_pins::WRONG_BUTTON};
constexpr uint32_t POLL_MS = 10;
constexpr uint32_t STABLE_MS = 20;

struct Button {
    bool ready = false;
    bool candidateHigh = true;
    uint32_t changedAt = 0;

    bool update(bool high, uint32_t now) {
        if (high != candidateHigh) {
            candidateHigh = high;
            changedAt = now;
            return false;
        }
        if (now - changedAt < STABLE_MS) return false;
        if (high) {
            ready = true;
            return false;
        }
        const bool pressed = ready;
        ready = false;
        return pressed;
    }
};
Button buttons[2];
uint32_t lastPolledAt = 0;
}

void begin() {
    lastPolledAt = millis();
    for (uint8_t index = 0; index < 2; ++index) {
        pinMode(PINS[index], INPUT_PULLUP);
        auto& button = buttons[index];
        button = Button{};
        const bool high = digitalRead(PINS[index]) == HIGH;
        button.ready = high;
        button.candidateHigh = high;
        button.changedAt = lastPolledAt;
    }
}

buzzer_inputs::Command poll() {
    using buzzer_inputs::Command;
    const uint32_t now = millis();
    if (now - lastPolledAt < POLL_MS) return Command::None;
    lastPolledAt = now;
    bool pressed[2];
    for (uint8_t index = 0; index < 2; ++index) {
        pressed[index] = buttons[index].update(digitalRead(PINS[index]) == HIGH, now);
    }
    if (pressed[0]) return Command::Correct;
    if (pressed[1]) return Command::Wrong;
    return Command::None;
}
}
