#include <Arduino.h>

#include "buzzer_inputs.h"
#include "continuity_inputs.h"
#include "led_outputs.h"
#include "judgment_buttons.h"
#include "serial_commands.h"
#include "sound_player.h"

using buzzer_inputs::Child;
using buzzer_inputs::Command;
using buzzer_inputs::Mode;

constexpr uint32_t BLINK_HALF_PERIOD_MS = 250;
constexpr uint32_t WRONG_TRANSITION_MS = 1000;
constexpr uint32_t STARTUP_LED_ON_MS = 200;

bool inputsReady = false;
bool ledWriteError = false;

uint8_t reportedCount = 0;
uint32_t firstPressedAt = 0;
bool wrongTransition = false;
uint32_t wrongAt = 0;
Child promotedChild = Child::None;

void reportMode(Mode mode) {
    Serial.printf("MODE mode=%s\n", mode == Mode::EndlessChance ? "endless_chance" : "first_only");
}

void setup() {
    Serial.begin(115200);
    Serial.println("BOOT");
    sound_player::begin();
    if (!led_outputs::begin()) {
        Serial.println("ERROR led_init_failed");
        return;
    }

    continuity_inputs::begin();
    // 起動時に導通を確認できた子機のLEDだけを点灯する。点灯チェック終了後に入力割り込みを登録する。
    for (uint8_t child = 0; child < buzzer_inputs::CHILD_COUNT; ++child) {
        if (!continuity_inputs::isConnected(child)) continue;
        if (!led_outputs::set(board_pins::expanderBit(child))) {
            Serial.println("ERROR led_startup_failed");
            return;
        }
        delay(STARTUP_LED_ON_MS);
        if (!led_outputs::set(0)) {
            Serial.println("ERROR led_startup_failed");
            return;
        }
    }

    judgment_buttons::begin();
    buzzer_inputs::begin();
    inputsReady = true;
    reportMode(Mode::EndlessChance);
}

void loop() {
    sound_player::poll();
    if (!inputsReady) {
        delay(10);
        return;
    }
    continuity_inputs::poll();
    const Command buttonCommand = judgment_buttons::poll();
    const Command command = buttonCommand != Command::None ? buttonCommand : serial_commands::poll();
    if (command == Command::Correct) sound_player::correct();
    else if (command == Command::Wrong) sound_player::wrong();
    const auto input = buzzer_inputs::poll(command);
    const auto& ranking = input.ranking;
    const uint32_t now = millis();
    if (input.modeChanged) {
        reportMode(input.mode);
    }
    if (input.correctChild != Child::None) {
        Serial.printf("JUDGE result=correct child=%u\n", static_cast<unsigned>(input.correctChild));
    } else if (input.wrongChild != Child::None) {
        promotedChild = ranking.count > 0 ? ranking.order[0].child : Child::None;
        Serial.printf("JUDGE result=wrong child=%u next_child=%u\n",
                      static_cast<unsigned>(input.wrongChild),
                      static_cast<unsigned>(promotedChild));
        sound_player::schedulePromotion(promotedChild != Child::None);
        // 先頭の削除分だけ報告済み件数を減らし、繰り上げを新規押下として出力しない。
        if (reportedCount > 0) {
            --reportedCount;
        }
        wrongTransition = true;
        wrongAt = now;
    } else if ((command == Command::Correct || command == Command::Wrong) && !input.resetNeeded) {
        Serial.println("ERROR no_answerer");
    }
    if (input.resetNeeded) {
        sound_player::cancelPromotion();
        reportedCount = 0;
        wrongTransition = false;
        Serial.println("RESET");
    }
    if (reportedCount == 0 && ranking.count != 0) {
        firstPressedAt = now;
    }
    for (; reportedCount < ranking.count; ++reportedCount) {
        if (reportedCount == 0) sound_player::press();
        Serial.printf("PRESS child=%u rank=%u elapsed_ms=%lu\n",
                      static_cast<unsigned>(ranking.order[reportedCount].child),
                      static_cast<unsigned>(reportedCount) + 1,
                      static_cast<unsigned long>(ranking.order[reportedCount].elapsedMs));
    }

    const Child first = ranking.order[0].child;
    const Child second = input.mode == Mode::EndlessChance ? ranking.order[1].child : Child::None;

    // 元の2着は点灯を維持し、1秒後に点滅を開始して後続のLEDを点灯する。
    if (wrongTransition && now - wrongAt >= WRONG_TRANSITION_MS) {
        wrongTransition = false;
        firstPressedAt = wrongAt + WRONG_TRANSITION_MS;
    }
    const bool blinkOn = ((now - firstPressedAt) / BLINK_HALF_PERIOD_MS) % 2 == 0;
    const Child litFirst = wrongTransition ? promotedChild : (blinkOn ? first : Child::None);
    uint16_t lights = 0;
    if (litFirst != Child::None) lights |= board_pins::expanderBit(static_cast<uint8_t>(litFirst) - 1);
    if (!wrongTransition && second != Child::None)
        lights |= board_pins::expanderBit(static_cast<uint8_t>(second) - 1);
    if (!led_outputs::set(lights)) {
        if (!ledWriteError) Serial.println("ERROR led_write_failed");
        ledWriteError = true;
    } else {
        ledWriteError = false;
    }
}
