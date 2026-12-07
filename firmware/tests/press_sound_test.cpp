#include <cassert>
#include <iostream>

#include "Adafruit_I2CDevice.h"
#include "../firmware.ino"

unsigned pressPlays() {
    unsigned count = 0;
    const auto& bytes = HardwareSerial::written;
    assert(bytes.size() % 10 == 0);
    for (size_t i = 0; i < bytes.size(); i += 10) {
        if (bytes[i + 3] == 0x12 && bytes[i + 5] == 0 && bytes[i + 6] == 2) ++count;
    }
    return count;
}
void pump() { for (int i = 0; i < 3; ++i) loop(); }
void command(char value) { Serial.input.push_back(value); pump(); }
void finish(uint8_t track) {
    const uint16_t check = static_cast<uint16_t>(0 - (0xFF + 0x06 + 0x3D + track));
    const uint8_t frame[] = {0x7E, 0xFF, 0x06, 0x3D, 0, 0, track,
                             static_cast<uint8_t>(check >> 8), static_cast<uint8_t>(check), 0xEF};
    HardwareSerial::incoming.insert(HardwareSerial::incoming.end(), std::begin(frame), std::end(frame));
    pump();
}
void pressPin(uint8_t pin) { setInputLevel(pin, LOW); pump(); }
void pair() {
    finish(2);
    command('r');
    setInputLevel(32, HIGH);
    setInputLevel(33, HIGH);
    testNow += 25;
    pump();
    pressPin(32);
    pressPin(33);
}

int main() {
    continuityInputs = 0xFF;
    setup();
    pump();
    assert(pressPlays() == 0);
    pressPin(32);
    assert(pressPlays() == 0);
    finish(1);
    command('r');
    setInputLevel(32, HIGH);
    testNow += 25;
    pressPin(32);
    assert(pressPlays() == 1);
    pressPin(33);
    assert(pressPlays() == 1);

    testNow += 100;
    command('x');
    const uint32_t promotedAt = testNow;
    testNow = promotedAt + 999;
    pump();
    assert(pressPlays() == 1);
    testNow = promotedAt + 1000;
    pump();
    assert(pressPlays() == 2);
    command('r');
    setInputLevel(32, HIGH);
    testNow += 25;
    pressPin(32);
    assert(pressPlays() == 2);

    for (char cancel : {'r', 'o', 'm'}) {
        pair();
        const unsigned before = pressPlays();
        command('x');
        command(cancel);
        testNow += 1000;
        pump();
        assert(pressPlays() == before);
    }
    finish(2);
    command('m');
    pair();
    const unsigned before = pressPlays();
    command('x');
    command('x');
    testNow += 1000;
    pump();
    assert(pressPlays() == before);

    command('m');
    pair();
    const unsigned firstOnly = pressPlays();
    command('x');
    testNow += 1000;
    pump();
    assert(pressPlays() == firstOnly);
    std::cout << "Press sound integration tests passed\n";
}
