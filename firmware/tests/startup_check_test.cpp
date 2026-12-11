#include <cassert>
#include <iostream>
#include <vector>

#include "Adafruit_I2CDevice.h"
#include "../firmware.ino"

std::vector<uint8_t> expectedLeds;
unsigned checkedLeds = 0;
std::string startupOutput;

void checkDelay(uint32_t duration) {
    assert(duration == 200);
    assert(testNow == checkedLeds * 200);
    assert(checkedLeds < expectedLeds.size());
    assert(mcpLevels[5] == (expectedLeds[checkedLeds] == 0 ? HIGH : LOW));
    assert(mcpLevels[4] == (expectedLeds[checkedLeds] == 1 ? HIGH : LOW));
    // チェック中は子機入力を着順として受け付けない。
    assert(!interrupts[32] && !interrupts[33]);
    assert(Serial.output == startupOutput);
    ++checkedLeds;
}

void checkStartup(uint8_t inputs, bool initOk = true, bool readOk = true) {
    testNow = 0;
    inputsReady = false;
    levels.fill(HIGH);
    for (auto& callback : interrupts) callback = nullptr;
    Serial.output.clear();
    mcpCalls.clear();
    checkedLeds = 0;
    expectedLeds.clear();
    continuityInputs = inputs;
    continuityBeginResult = initOk;
    continuityReadResult = readOk;
    startupOutput = "BOOT\n";
    if (!initOk || !readOk) {
        startupOutput += initOk ? "ERROR continuity_read_failed\n" : "ERROR continuity_init_failed\n";
        startupOutput += continuityReport("unknown", "unknown", "unknown");
    } else {
        for (uint8_t child = 0; child < 12; ++child) {
            const bool connected = child < 6 && !(inputs & (1U << (5 - child)));
            if (connected) expectedLeds.push_back(child);
            startupOutput += "CONTINUITY child=" + std::to_string(child + 1) +
                             " connected=" + (connected ? "1\n" : "0\n");
        }
    }
    onTestDelay = checkDelay;
    setup();
    onTestDelay = nullptr;
    assert(checkedLeds == expectedLeds.size() && testNow == checkedLeds * 200);
    assert(mcpLevels[5] == LOW && mcpLevels[4] == LOW);
    assert(interrupts[32] && interrupts[33]);
    assert(inputsReady);
    assert(Serial.output == startupOutput + "MODE mode=endless_chance\n");
    if (expectedLeds.empty()) {
        // 初期化時の全消灯以外に出力を書き込まない。
        for (const auto& call : mcpCalls) {
            if (call.find("register=20 ") == 0 || call.find("register=21 ") == 0)
                assert(call == "register=20 value=0" || call == "register=21 value=0");
        }
    }
    assert(!continuity_inputs::isConnected(2) && !continuity_inputs::isConnected(255));
    Serial.output.clear();
    loop();
    assert(Serial.output.empty());
    assert(buzzer_inputs::poll().ranking.count == 0);
}

int main() {
    checkStartup(0xFF);  // 未接続：点灯も待機もなし。
    checkStartup(0xDF);  // 子機1のみ。
    checkStartup(0xEF);  // 子機2のみ。
    checkStartup(0xCF, false);  // 初期化失敗：状態不明は点灯しない。
    checkStartup(0xCF, true, false);  // 読み取り失敗も点灯しない。
    checkStartup(0xCF);  // 両方：1→2の順に計400 ms点灯。

    testNow += 75;
    setInputLevel(33, LOW);
    loop();
    assert(Serial.output == "PRESS child=2 rank=1 elapsed_ms=75\n");
    assert(mcpLevels[5] == LOW && mcpLevels[4] == HIGH);
    std::cout << "Startup check integration tests passed\n";
}
