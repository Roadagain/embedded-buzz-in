#pragma once

#include <stdint.h>

namespace continuity_inputs {

// 初期化済みWireバス上のMCP23017（0x21）を内部プルアップ付き入力に設定し、導通状態を出力する。
// 初期化失敗時は状態不明とし、再起動まで検知を停止する。
void begin();
// loopから呼ぶ。100 ms周期で読み取り、連続する読み取りで同じ状態が確認できたときに、その状態の変化を出力する。
// 読み取り失敗時は状態不明とし、復旧後に100 msの安定確認をやり直す。
void poll();
// 子機インデックス（0始まり）の確定済み導通状態。状態不明・範囲外はfalse。
bool isConnected(uint8_t childIndex);

}  // namespace continuity_inputs
