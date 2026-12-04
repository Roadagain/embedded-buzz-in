#include <cassert>
#include <iostream>

#include "Adafruit_I2CDevice.h"
#include "../firmware.ino"

const std::vector<uint8_t> volume = {0x7E, 0xFF, 0x06, 0x06, 1, 0, 10, 0xFE, 0xEA, 0xEF};
const std::vector<uint8_t> play = {0x7E, 0xFF, 0x06, 0x12, 1, 0, 1, 0xFE, 0xE7, 0xEF};
const std::vector<uint8_t> ack = {0x7E, 0xFF, 0x06, 0x41, 0, 0, 0, 0xFE, 0xBA, 0xEF};

void receive(const std::vector<uint8_t>& frame) {
    HardwareSerial::incoming.insert(HardwareSerial::incoming.end(), frame.begin(), frame.end());
}

int main() {
    HardwareSerial::autoAck = false;
    continuityInputs = 0xFF;
    setup();
    assert(inputsReady && testNow == 0);
    assert(HardwareSerial::baud == 9600);
    assert(HardwareSerial::rx == 34 && HardwareSerial::tx == 14);
    assert(!HardwareSerial::rxPullEnabledAtBegin);
    assert(HardwareSerial::written == volume);
    testNow = 100;
    setInputLevel(32, LOW);
    loop();
    assert(testNow == 100 && HardwareSerial::written == volume);
    assert(Serial.output.find("PRESS child=1 rank=1 elapsed_ms=100\n") != std::string::npos);
    HardwareSerial::incoming.insert(HardwareSerial::incoming.end(), ack.begin(), ack.begin() + 4);
    loop();
    assert(HardwareSerial::written == volume && testNow == 100);
    HardwareSerial::incoming.insert(HardwareSerial::incoming.end(), ack.begin() + 4, ack.end());
    loop();
    auto expected = volume;
    expected.insert(expected.end(), play.begin(), play.end());
    assert(HardwareSerial::written == expected && testNow == 100);
    receive(ack);
    loop();
    Serial.input.push_back('r');
    testNow = 10000;
    loop();
    assert(HardwareSerial::written == expected);

    Serial.output.clear();
    const std::vector<uint8_t> error = {0x7E, 0xFF, 0x06, 0x40, 0, 0, 4, 0xFE, 0xB7, 0xEF};
    receive(error);
    loop();
    assert(Serial.output == "ERROR audio_player code=4\n");
    Serial.output.clear();
    auto corrupt = error;
    corrupt[8] ^= 1;
    receive(corrupt);
    loop();
    loop();
    assert(Serial.output == "ERROR audio_protocol type=1\n");

    HardwareSerial::written.clear();
    Serial.output.clear();
    startup_sound::begin();
    const uint32_t since = testNow;
    testNow += 499;
    loop();
    assert(testNow == since + 499 && Serial.output.empty());
    testNow += 1;
    loop();
    assert(Serial.output == "ERROR audio_ack_timeout\n");
    receive(ack);
    loop();
    assert(HardwareSerial::written == volume);
    loop();
    assert(Serial.output == "ERROR audio_ack_timeout\n");

    HardwareSerial::written.clear();
    Serial.output.clear();
    startup_sound::begin();
    receive(error);
    loop();
    receive(ack);
    loop();
    assert(HardwareSerial::written == volume);
    assert(Serial.output == "ERROR audio_player code=4\n");
    std::cout << "Startup sound integration tests passed\n";
}
