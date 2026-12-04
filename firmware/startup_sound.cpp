#include "startup_sound.h"

#include <Arduino.h>
#include <DFRobotDFPlayerMini.h>

namespace startup_sound {
namespace {
constexpr int RX_PIN = 34;
constexpr int TX_PIN = 14;
constexpr uint8_t VOLUME = 10;
constexpr uint32_t ACK_TIMEOUT_MS = 500;

HardwareSerial playerSerial(2);
DFRobotDFPlayerMini player;
bool waitingForVolumeAck = false;
uint32_t volumeSentAt = 0;
}

void begin() {
    playerSerial.enableRxInternalPull(false);
    playerSerial.begin(9600, SERIAL_8N1, RX_PIN, TX_PIN);
    player = DFRobotDFPlayerMini{};
    player.begin(playerSerial, true, false);
    player.volume(VOLUME);
    volumeSentAt = millis();
    waitingForVolumeAck = true;
}

void poll() {
    if (player.available()) {
        const uint8_t type = player.readType();
        if (type == DFPlayerError) {
            Serial.printf("ERROR audio_player code=%u\n", static_cast<unsigned>(player.read()));
            waitingForVolumeAck = false;
        } else if (type == WrongStack) {
            Serial.printf("ERROR audio_protocol type=%u\n", static_cast<unsigned>(type));
            waitingForVolumeAck = false;
        }
    }
    if (!waitingForVolumeAck) return;
    // DFRobotDFPlayerMini 1.0.6 clears this public flag when available() parses an ACK.
    if (!player._isSending) {
        player.playMp3Folder(1);
        waitingForVolumeAck = false;
    } else if (millis() - volumeSentAt >= ACK_TIMEOUT_MS) {
        Serial.println("ERROR audio_ack_timeout");
        waitingForVolumeAck = false;
    }
}
}
