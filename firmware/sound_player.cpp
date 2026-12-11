#include "sound_player.h"
#include "board_pins.h"

#include <Arduino.h>
#include <DFRobotDFPlayerMini.h>

namespace sound_player {
namespace {
constexpr int RX_PIN = board_pins::ESP_RX_FROM_DFPLAYER;
constexpr int TX_PIN = board_pins::ESP_TX_TO_DFPLAYER;
constexpr uint8_t VOLUME = 10;
constexpr uint32_t ACK_TIMEOUT_MS = 500;
constexpr uint32_t PROMOTION_DELAY_MS = 1000;

HardwareSerial playerSerial(2);
DFRobotDFPlayerMini player;
bool waitingForVolumeAck = false;
uint32_t commandSentAt = 0;
bool playing = false;
bool pressPending = false;
bool promotionPending = false;
uint32_t promotionAt = 0;
constexpr uint8_t JUDGE_QUEUE_SIZE = 16;
uint8_t judgeTracks[JUDGE_QUEUE_SIZE]{};
uint8_t judgeHead = 0;
uint8_t judgeCount = 0;

void play(uint16_t track) {
    player.playMp3Folder(track);
    playing = true;
    commandSentAt = millis();
}

void fail() {
    waitingForVolumeAck = false;
    pressPending = false;
    playing = false;
    judgeCount = 0;
    player._isSending = false;
}

void enqueueJudge(uint8_t track) {
    if (judgeCount == JUDGE_QUEUE_SIZE) {
        Serial.println("ERROR audio_queue_full");
        return;
    }
    judgeTracks[(judgeHead + judgeCount) % JUDGE_QUEUE_SIZE] = track;
    ++judgeCount;
}
}

void begin() {
    playerSerial.enableRxInternalPull(false);
    playerSerial.begin(9600, SERIAL_8N1, RX_PIN, TX_PIN);
    player = DFRobotDFPlayerMini{};
    player.begin(playerSerial, true, false);
    player.volume(VOLUME);
    commandSentAt = millis();
    waitingForVolumeAck = true;
    playing = false;
    pressPending = false;
    promotionPending = false;
    judgeHead = 0;
    judgeCount = 0;
}

void poll() {
    if (player.available()) {
        const uint8_t type = player.readType();
        if (type == DFPlayerError) {
            Serial.printf("ERROR audio_player code=%u\n", static_cast<unsigned>(player.read()));
            fail();
        } else if (type == WrongStack) {
            Serial.printf("ERROR audio_protocol type=%u\n", static_cast<unsigned>(type));
            fail();
        } else if (type == DFPlayerPlayFinished) {
            playing = false;
        }
    }
    if (promotionPending && millis() - promotionAt >= PROMOTION_DELAY_MS) {
        promotionPending = false;
        pressPending = true;
    }
    if (player._isSending && millis() - commandSentAt >= ACK_TIMEOUT_MS) {
        Serial.println("ERROR audio_ack_timeout");
        fail();
        return;
    }
    // DFRobotDFPlayerMini 1.0.6 clears this public flag when available() parses an ACK.
    if (player._isSending) return;
    if (waitingForVolumeAck) {
        play(1);
        waitingForVolumeAck = false;
    } else if (judgeCount != 0) {
        play(judgeTracks[judgeHead]);
        judgeHead = (judgeHead + 1) % JUDGE_QUEUE_SIZE;
        --judgeCount;
    } else if (pressPending) {
        play(2);
        pressPending = false;
    }
}

void press() {
    cancelPromotion();
    if (!playing && !waitingForVolumeAck && !player._isSending && judgeCount == 0) {
        pressPending = true;
    }
}

void correct() {
    cancelPromotion();
    enqueueJudge(3);
}

void wrong() {
    cancelPromotion();
    enqueueJudge(4);
}

void schedulePromotion(bool hasNext) {
    cancelPromotion();
    promotionPending = hasNext;
    promotionAt = millis();
}

void cancelPromotion() {
    promotionPending = false;
    pressPending = false;
}
}
