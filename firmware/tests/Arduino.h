#pragma once

#include <array>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <string>
#include <vector>

#define ARDUINO_ISR_ATTR
#define INPUT_PULLUP 2
#define OUTPUT 1
#define LOW 0
#define HIGH 1
#define FALLING 2
#define CHANGE 3
using portMUX_TYPE = int;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(mux) ((void)(mux))
#define portEXIT_CRITICAL(mux) ((void)(mux))
#define portENTER_CRITICAL_ISR(mux) ((void)(mux))
#define portEXIT_CRITICAL_ISR(mux) ((void)(mux))

inline uint32_t testNow = 0;
// 未操作の子機入力はプルアップされている。LOWを設定すれば起動時から押されている状態も模擬できる。
inline auto levels = [] {
    std::array<int, 40> values{};
    values.fill(HIGH);
    return values;
}();
inline int pinModes[40]{};
inline int interruptModes[40]{};
inline void (*interrupts[40])(void*){};
inline void* contexts[40]{};
inline uint32_t millis() { return testNow; }
inline void (*onTestDelay)(uint32_t) = nullptr;
inline void delay(uint32_t duration) {
    if (onTestDelay) onTestDelay(duration);
    testNow += duration;
}
inline void pinMode(uint8_t pin, int mode) { pinModes[pin] = mode; }
inline int digitalRead(uint8_t pin) { return levels[pin]; }
inline void digitalWrite(uint8_t pin, int level) { levels[pin] = level; }
inline void attachInterruptArg(uint8_t pin, void (*callback)(void*), void* context, int mode) {
    interrupts[pin] = callback;
    contexts[pin] = context;
    interruptModes[pin] = mode;
}

inline void setInputLevel(uint8_t pin, int level) {
    const int previous = levels[pin];
    levels[pin] = level;
    if (previous != level && interrupts[pin] &&
        (interruptModes[pin] == CHANGE || (interruptModes[pin] == FALLING && level == LOW))) {
        interrupts[pin](contexts[pin]);
    }
}

struct TestSerial {
    std::string output;
    std::deque<char> input;
    void begin(int) {}
    int read() {
        if (input.empty()) return -1;
        const char value = input.front();
        input.pop_front();
        return value;
    }
    void println(const char* line) { output += std::string(line) + "\n"; }
    template <typename... Args> void printf(const char* format, Args... args) {
        char buffer[256];
        std::snprintf(buffer, sizeof(buffer), format, args...);
        output += buffer;
    }
};
inline TestSerial Serial;

#define SERIAL_8N1 0x800001c
struct Stream {
    virtual ~Stream() = default;
    virtual int available() = 0;
    virtual int read() = 0;
    virtual size_t write(const uint8_t* data, size_t length) = 0;
};
struct HardwareSerial : Stream {
    explicit HardwareSerial(int) {}
    inline static std::vector<uint8_t> written;
    inline static std::deque<uint8_t> incoming;
    inline static int baud = 0, rx = -1, tx = -1;
    inline static bool rxPullEnabled = true, rxPullEnabledAtBegin = true;
    inline static bool autoAck = true;
    bool enableRxInternalPull(bool enable) {
        rxPullEnabled = enable;
        return true;
    }
    void begin(int speed, uint32_t, int rxPin, int txPin) {
        rxPullEnabledAtBegin = rxPullEnabled;
        baud = speed;
        rx = rxPin;
        tx = txPin;
    }
    size_t write(const uint8_t* data, size_t length) {
        written.insert(written.end(), data, data + length);
        if (autoAck && length == 10 && data[4] == 1) {
            const uint8_t ack[] = {0x7E, 0xFF, 0x06, 0x41, 0, 0, 0, 0xFE, 0xBA, 0xEF};
            incoming.insert(incoming.end(), std::begin(ack), std::end(ack));
        }
        return length;
    }
    int available() { return static_cast<int>(incoming.size()); }
    int read() {
        if (incoming.empty()) return -1;
        const uint8_t value = incoming.front();
        incoming.pop_front();
        return value;
    }
};
