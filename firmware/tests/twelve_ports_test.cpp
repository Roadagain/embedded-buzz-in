#include <cassert>
#include "Adafruit_I2CDevice.h"
#include "../firmware.ino"

int main() {
    continuityInputs = 0xDF;   // J1
    continuityInputsB = 0xDF;  // J12
    setup();
    assert(testNow == 400);
    for (unsigned i = 0; i < 12; ++i)
        assert(continuity_inputs::isConnected(i) == (i == 0 || i == 11));

    const uint8_t pins[] = {4, 32, 16, 33, 17, 25, 14, 23, 27, 19, 26, 18};
    const unsigned children[] = {12, 1, 11, 2, 10, 3, 9, 4, 8, 5, 7, 6};
    setInputLevel(4, LOW);
    loop();
    assert(buzzer_inputs::poll().ranking.count == 1);
    Serial.input.push_back('r');
    loop();
    assert(buzzer_inputs::poll().ranking.count == 0);
    setInputLevel(4, HIGH);
    testNow += 20;
    Serial.output.clear();
    std::string expected;
    for (unsigned i = 0; i < 12; ++i) {
        ++testNow;
        setInputLevel(pins[i], LOW);
        expected += "PRESS child=" + std::to_string(children[i]) + " rank=" +
                    std::to_string(i + 1) + " elapsed_ms=" + std::to_string(i + 21) + "\n";
    }
    loop();
    assert(Serial.output == expected);
    assert(mcpRegisters[0x14] == 0x20 && mcpRegisters[0x15] == 0x20);
    setInputLevel(4, HIGH);
    testNow += 20;
    setInputLevel(4, LOW);
    assert(buzzer_inputs::poll().ranking.count == 12);
    Serial.input.push_back('x');
    loop();
    testNow += 1000;
    loop();
    assert(mcpRegisters[0x14] == 0x20 && mcpRegisters[0x15] == 0x10);
    setInputLevel(4, HIGH);
    testNow += 20;
    setInputLevel(4, LOW);
    const auto ranking = buzzer_inputs::poll().ranking;
    assert(ranking.count == 12);
    for (unsigned i = 0; i < 12; ++i)
        assert(static_cast<unsigned>(ranking.order[i].child) == children[(i + 1) % 12]);
    Serial.input.push_back('r');
    loop();
    assert(buzzer_inputs::poll().ranking.count == 0);
    assert(mcpRegisters[0x14] == 0 && mcpRegisters[0x15] == 0);
}
