#include <cassert>
#include <iostream>

#include "Adafruit_I2CDevice.h"
#include "../firmware.ino"

void tick(uint32_t now) { testNow = now; loop(); }
void sample() { tick(testNow + 100); }
void expect(const std::string& output) {
    if (Serial.output != output) {
        std::cerr << "Expected:\n" << output << "Actual:\n" << Serial.output;
    }
    assert(Serial.output == output);
    Serial.output.clear();
}

int main() {
    continuityInputs = 0xDF;  // 子機1のみ導通あり。
    setup();
    expect("BOOT\n" + continuityReport("1", "0", "0") + "MODE mode=endless_chance\n");
    assert(continuityRegisters[0x00] == 0x7F && continuityRegisters[0x01] == 0x7F);
    assert(continuityRegisters[0x0C] == 0x3F && continuityRegisters[0x0D] == 0x3F);
    assert(continuityRegisters[0x02] == 0 && continuityRegisters[0x03] == 0);
    assert(continuityRegisters[0x04] == 0 && continuityRegisters[0x05] == 0);
    assert(continuityRegisters[0x14] == 0 && continuityRegisters[0x15] == 0);
    assert(mcpAddress == 0x20 && mcpRegisters[0x00] == 0x40);
    // 点灯チェック中にも100 msが経過するため、最初のloopで読み取りを行う。
    loop();
    expect("");
    const uint32_t start = testNow;
    const unsigned reads = continuityReads;
    tick(start + 99);
    assert(continuityReads == reads);  // 100 ms未満では読み取らない。
    tick(start + 100);
    assert(continuityReads == reads + 1);
    expect("");

    // GPIO12/14は導通確認に使わない。
    levels[12] = LOW;
    levels[14] = LOW;
    sample();
    expect("");

    // 候補が元に戻ると確定せず、再度連続した読み取りを待つ。
    continuityInputs = 0xFF;
    sample();
    expect("");
    continuityInputs = 0xDF;
    sample();
    expect("");
    continuityInputs = 0xFF;
    sample();
    expect("");
    const unsigned beforeConfirm = continuityReads;
    tick(testNow + 99);
    assert(continuityReads == beforeConfirm);
    expect("");
    tick(testNow + 1);
    expect("CONTINUITY child=1 connected=0\n");

    continuityInputs = 0xEF;
    sample();
    expect("");
    sample();
    expect("CONTINUITY child=2 connected=1\n");

    // 読み取り失敗をLOWと誤判定せず、状態不明を一度だけ通知する。
    continuityReadResult = false;
    sample();
    expect("ERROR continuity_read_failed\n" + continuityReport("unknown", "unknown", "unknown"));
    sample();
    expect("");
    continuityReadResult = true;
    sample();
    expect("");
    sample();
    expect(continuityReport("0", "1", "0"));

    // 確認途中で失敗した場合も、復旧後に連続した読み取りを待つ。
    continuityInputs = 0xCF;
    sample();
    expect("");
    continuityReadResult = false;
    sample();
    expect("ERROR continuity_read_failed\n" + continuityReport("unknown", "unknown", "unknown"));
    continuityReadResult = true;
    sample();
    expect("");
    sample();
    expect(continuityReport("1", "1", "0"));

    // millis()周回をまたいでも100 ms周期と状態確定を維持する。
    continuityInputs = 0xFF;
    tick(UINT32_MAX - 49);
    const unsigned beforeWrap = continuityReads;
    tick(49);
    assert(continuityReads == beforeWrap);
    expect("");
    tick(50);
    assert(continuityReads == beforeWrap + 1);
    expect("CONTINUITY child=1 connected=0\nCONTINUITY child=2 connected=0\n");

    // 導通なしでも早押し受付・LED表示は継続する。
    setInputLevel(32, LOW);
    setInputLevel(33, LOW);
    loop();
    assert(buzzer_inputs::poll().ranking.count == 2);
    assert(mcpLevels[5] == HIGH && mcpLevels[4] == HIGH);
    assert(Serial.output.find("CONTINUITY") == std::string::npos);
    Serial.output.clear();

    // 読み取り失敗中も早押し順位を保持する。
    continuityReadResult = false;
    sample();
    expect("ERROR continuity_read_failed\n" + continuityReport("unknown", "unknown", "unknown"));
    assert(buzzer_inputs::poll().ranking.count == 2);
    assert(mcpLevels[5] == HIGH && mcpLevels[4] == HIGH);
    continuityReadResult = true;

    // 初期化失敗は状態不明。入力受付は維持し、読み取りはしない。
    for (int failure : {-1, 0x05, 0x0A, 0x04, 0x14, 0x15, 0x00, 0x01, 0x02, 0x03, 0x0C, 0x0D}) {
        continuityBeginResult = failure != -1;
        continuityFailRegister = failure;
        setup();
        expect("BOOT\nERROR continuity_init_failed\n" + continuityReport("unknown", "unknown", "unknown") + "MODE mode=endless_chance\n");
        assert(inputsReady);
        const unsigned before = continuityReads;
        testNow += 100;
        continuity_inputs::poll();
        assert(continuityReads == before);
    }
    continuityBeginResult = true;
    continuityFailRegister = -1;
    // 起動時の初回読み取り失敗からも復旧できる。
    continuityReadResult = false;
    continuity_inputs::begin();
    expect("ERROR continuity_read_failed\n" + continuityReport("unknown", "unknown", "unknown"));
    continuityReadResult = true;
    testNow += 100;
    continuity_inputs::poll();
    expect("");
    testNow += 100;
    continuity_inputs::poll();
    expect(continuityReport("0", "0", "0"));
    // 通常のポーリングでは設定・出力を書き換えない。
    const unsigned writes = continuityWrites;
    sample();
    assert(continuityWrites == writes);
    expect("");

    // ESP32だけの再起動時は以前のBANK・極性・方向設定を引き継がない。
    for (uint8_t config : {0x00, 0xA0}) {
        continuityRegisters.fill(0xFF);
        continuityRegisters[0x0A] = config;
        continuity_inputs::begin();
        expect(continuityReport("0", "0", "0"));
        assert(continuityRegisters[0x0A] == 0);
        assert(continuityRegisters[0x00] == 0x7F && continuityRegisters[0x01] == 0x7F);
        assert(continuityRegisters[0x02] == 0 && continuityRegisters[0x03] == 0);
        assert(continuityRegisters[0x0C] == 0x3F && continuityRegisters[0x0D] == 0x3F);
        assert(continuityRegisters[0x14] == 0 && continuityRegisters[0x15] == 0);
        // LED用ICの設定は独立している。
        assert(mcpRegisters[0x00] == 0x40 && mcpRegisters[0x0C] == 0);
    }
    std::cout << "Continuity integration tests passed\n";
}
