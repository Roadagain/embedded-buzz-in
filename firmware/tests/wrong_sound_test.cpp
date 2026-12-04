#include <cassert>
#include <iostream>

#include "Adafruit_I2CDevice.h"
#include "../firmware.ino"

std::vector<uint8_t> tracks() {
    std::vector<uint8_t> result;
    const auto& bytes = HardwareSerial::written;
    assert(bytes.size() % 10 == 0);
    for (size_t i = 0; i < bytes.size(); i += 10) {
        if (bytes[i + 3] == 0x12) result.push_back(bytes[i + 6]);
    }
    return result;
}
unsigned plays(uint8_t track) {
    unsigned count = 0;
    for (uint8_t value : tracks()) if (value == track) ++count;
    return count;
}
void pump() { for (int i = 0; i < 3; ++i) loop(); }
void command(char value) { Serial.input.push_back(value); pump(); }
void ack() {
    const uint8_t frame[] = {0x7E, 0xFF, 0x06, 0x41, 0, 0, 0, 0xFE, 0xBA, 0xEF};
    HardwareSerial::incoming.insert(HardwareSerial::incoming.end(), std::begin(frame), std::end(frame));
    pump();
}
void pair() {
    command('r');
    setInputLevel(32, HIGH);
    setInputLevel(33, HIGH);
    testNow += 25;
    setInputLevel(32, LOW);
    setInputLevel(33, LOW);
    pump();
}

int main() {
    continuityInputs = 0xFF;
    setup();
    pump();
    Serial.output.clear();
    command('x');
    assert(plays(4) == 1);
    assert(Serial.output == "ERROR no_answerer\n");
    pair();
    Serial.output.clear();
    command('x');
    assert(Serial.output == "JUDGE result=wrong child=1 next_child=2\n");
    assert(buzzer_inputs::poll().ranking.count == 1);
    assert(mcpLevels[0] == LOW && mcpLevels[1] == HIGH);
    assert(plays(4) == 2);
    const unsigned pressBefore = plays(2);
    const uint32_t promotedAt = testNow;
    testNow = promotedAt + 999;
    pump();
    assert(plays(2) == pressBefore);
    testNow = promotedAt + 1000;
    pump();
    assert(plays(2) == pressBefore + 1);

    pair();
    command('x');
    const unsigned beforeCancel = plays(2);
    command('x');
    assert(buzzer_inputs::poll().ranking.count == 0);
    testNow += 1000;
    pump();
    assert(plays(2) == beforeCancel);

    for (char cancel : {'r', 'o', 'm'}) {
        pair();
        command('x');
        const unsigned before = plays(2);
        command(cancel);
        testNow += 1000;
        pump();
        assert(plays(2) == before);
    }

    pair();
    Serial.output.clear();
    const unsigned beforeFirstOnly = plays(4);
    const unsigned firstOnlyPress = plays(2);
    command('x');
    assert(plays(4) == beforeFirstOnly + 1);
    assert(Serial.output == "JUDGE result=wrong child=1 next_child=0\nRESET\n");
    assert(buzzer_inputs::poll().ranking.count == 0);
    assert(mcpLevels[0] == LOW && mcpLevels[1] == LOW);
    testNow += 1000;
    pump();
    assert(plays(2) == firstOnlyPress);
    Serial.output.clear();
    command('x');
    assert(plays(4) == beforeFirstOnly + 2 && Serial.output == "ERROR no_answerer\n");

    HardwareSerial::autoAck = false;
    const size_t offset = tracks().size();
    command('x');
    command('o');
    command('x');
    assert(tracks().size() == offset + 1);
    const uint32_t now = testNow;
    ack();
    ack();
    ack();
    const auto played = tracks();
    assert(played.size() == offset + 3);
    assert(played[offset] == 4 && played[offset + 1] == 3 && played[offset + 2] == 4);
    assert(testNow == now);
    std::cout << "Wrong sound integration tests passed\n";
}
