#include <cassert>
#include <iostream>

#include "Adafruit_I2CDevice.h"
#include "../firmware.ino"

constexpr uint8_t RELEASED = 3;
constexpr uint8_t CORRECT = 2;
constexpr uint8_t WRONG = 1;
constexpr uint8_t BOTH = 0;

unsigned plays(uint8_t track) {
    unsigned count = 0;
    const auto& bytes = HardwareSerial::written;
    for (size_t i = 0; i < bytes.size(); i += 10) {
        if (bytes[i + 3] == 0x12 && bytes[i + 6] == track) ++count;
    }
    return count;
}
void pump() { for (int i = 0; i < 3; ++i) loop(); }
void tick(uint32_t now) { testNow = now; loop(); }
void command(char value) { Serial.input.push_back(value); pump(); }
void setButtons(uint8_t inputs) {
    setInputLevel(5, inputs & 1 ? HIGH : LOW);
    setInputLevel(15, inputs & 2 ? HIGH : LOW);
}
void stable(uint8_t inputs) {
    setButtons(inputs);
    tick(testNow + 10);
    tick(testNow + 20);
    pump();
}
void release() { stable(RELEASED); }

int main() {
    continuityInputs = 0xFF;
    setup();
    pump();
    assert(pinModes[5] == INPUT_PULLUP && pinModes[15] == INPUT_PULLUP);
    assert(continuityRegisters[0x01] == 0x7F && continuityRegisters[0x0D] == 0x3F);
    assert(continuityRegisters[0x0C] == 0x3F && continuityRegisters[0x15] == 0);
    Serial.output.clear();
    setButtons(CORRECT);
    tick(10);
    tick(20);
    tick(29);
    assert(plays(3) == 0 && Serial.output.empty());
    tick(30);
    pump();
    assert(plays(3) == 1 && Serial.output == "ERROR no_answerer\n");
    tick(300);
    pump();
    assert(plays(3) == 1);
    release();
    setButtons(CORRECT);
    tick(testNow + 10);
    setButtons(RELEASED);
    tick(testNow + 10);
    setButtons(CORRECT);
    tick(testNow + 10);
    tick(testNow + 10);
    assert(plays(3) == 1);
    tick(testNow + 10);
    pump();
    assert(plays(3) == 2);

    release();
    setInputLevel(32, LOW);
    pump();
    Serial.output.clear();
    stable(CORRECT);
    assert(plays(3) == 3);
    assert(Serial.output == "JUDGE result=correct child=1\nRESET\n");
    assert(buzzer_inputs::poll().ranking.count == 0);

    release();
    setInputLevel(32, HIGH);
    testNow += 25;
    setInputLevel(32, LOW);
    setInputLevel(33, LOW);
    pump();
    Serial.output.clear();
    stable(WRONG);
    assert(plays(4) == 1);
    assert(Serial.output == "JUDGE result=wrong child=1 next_child=2\n");
    assert(buzzer_inputs::poll().ranking.count == 1);
    assert(mcpLevels[5] == LOW && mcpLevels[4] == HIGH);
    release();
    command('m');
    setInputLevel(33, HIGH);
    testNow += 25;
    setInputLevel(33, LOW);
    pump();
    Serial.output.clear();
    stable(WRONG);
    assert(plays(4) == 2 && buzzer_inputs::poll().ranking.count == 0);
    assert(Serial.output == "JUDGE result=wrong child=2 next_child=0\nRESET\n");

    release();
    const unsigned correctBefore = plays(3), wrongBefore = plays(4);
    stable(BOTH);
    assert(plays(3) == correctBefore + 1 && plays(4) == wrongBefore);
    tick(testNow + 100);
    pump();
    assert(plays(4) == wrongBefore);

    release();
    setButtons(CORRECT);
    tick(testNow + 10);
    Serial.output.clear();
    Serial.input.push_back('x');
    tick(testNow + 20);
    assert(Serial.input.size() == 1 && Serial.output == "ERROR no_answerer\n");
    pump();
    assert(Serial.input.empty());
    assert(plays(3) == correctBefore + 2 && plays(4) == wrongBefore + 1);

    release();
    continuityReadResult = false;
    tick(testNow + 100);
    const unsigned beforeFault = plays(3);
    stable(CORRECT);
    assert(plays(3) == beforeFault + 1);
    continuityReadResult = true;

    setButtons(BOTH);
    Serial.output.clear();
    setup();
    pump();
    const unsigned atBoot = plays(3) + plays(4);
    tick(testNow + 100);
    pump();
    assert(plays(3) + plays(4) == atBoot);
    release();
    stable(WRONG);
    assert(plays(3) + plays(4) == atBoot + 1);

    release();
    tick(UINT32_MAX - 15);
    tick(5);
    setButtons(CORRECT);
    tick(15);
    tick(35);
    pump();
    assert(plays(3) + plays(4) == atBoot + 2);

    setButtons(RELEASED);
    continuityFailRegister = 0x0D;
    setup();
    pump();
    const unsigned beforeInitFailure = plays(4);
    stable(WRONG);
    assert(plays(4) == beforeInitFailure + 1);
    assert(inputsReady && continuityRegisters[0x0D] == 0x3F);
    std::cout << "Judgment button integration tests passed\n";
}
