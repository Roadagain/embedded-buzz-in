#include <cassert>
#include <iostream>

#include "Adafruit_I2CDevice.h"
#include "../firmware.ino"

unsigned plays(uint8_t track) {
    unsigned count = 0;
    const auto& bytes = HardwareSerial::written;
    assert(bytes.size() % 10 == 0);
    for (size_t i = 0; i < bytes.size(); i += 10) {
        if (bytes[i + 3] == 0x12 && bytes[i + 5] == 0 && bytes[i + 6] == track) ++count;
    }
    return count;
}
void pump() { for (int i = 0; i < 3; ++i) loop(); }
void command(char value) { Serial.input.push_back(value); pump(); }
void ack() {
    const uint8_t frame[] = {0x7E, 0xFF, 0x06, 0x41, 0, 0, 0, 0xFE, 0xBA, 0xEF};
    HardwareSerial::incoming.insert(HardwareSerial::incoming.end(), std::begin(frame), std::end(frame));
    pump();
}

int main() {
    continuityInputs = 0xFF;
    setup();
    pump();
    assert(plays(1) == 1 && plays(3) == 0);
    for (int mode = 0; mode < 2; ++mode) {
        if (mode == 1) command('m');
        const unsigned before = plays(3);
        Serial.output.clear();
        command('o');
        assert(plays(3) == before + 1);
        assert(Serial.output == "ERROR no_answerer\n");
        setInputLevel(32, HIGH);
        testNow += 25;
        setInputLevel(32, LOW);
        pump();
        Serial.output.clear();
        command('o');
        assert(plays(3) == before + 2);
        assert(Serial.output == "JUDGE result=correct child=1\nRESET\n");
        assert(buzzer_inputs::poll().ranking.count == 0);
        assert(mcpLevels[0] == LOW && mcpLevels[1] == LOW);
        command('o');
        command('o');
        assert(plays(3) == before + 4);
    }

    command('m');
    setInputLevel(32, HIGH);
    testNow += 25;
    setInputLevel(32, LOW);
    setInputLevel(33, LOW);
    pump();
    command('x');
    const unsigned pressBefore = plays(2);
    command('o');
    testNow += 1000;
    pump();
    assert(plays(2) == pressBefore);

    HardwareSerial::autoAck = false;
    const unsigned before = plays(3);
    const unsigned wrongBefore = plays(4);
    command('o');
    command('o');
    command('o');
    assert(plays(3) == before + 1);
    const uint32_t now = testNow;
    ack();
    assert(plays(3) == before + 2 && testNow == now);
    ack();
    assert(plays(3) == before + 3 && testNow == now);
    ack();
    pump();
    assert(plays(3) == before + 3 && plays(4) == wrongBefore);
    Serial.output.clear();
    const unsigned queuedBefore = plays(3);
    for (int i = 0; i < 18; ++i) command('o');
    assert(plays(3) == queuedBefore + 1);
    assert(Serial.output.find("ERROR audio_queue_full\n") != std::string::npos);
    for (int i = 0; i < 16; ++i) ack();
    assert(plays(3) == queuedBefore + 17);
    ack();
    std::cout << "Correct sound integration tests passed\n";
}
