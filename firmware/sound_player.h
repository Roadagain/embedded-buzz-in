#pragma once

namespace sound_player {
void begin();
void poll();
void press();
void correct();
void schedulePromotion(bool hasNext);
void cancelPromotion();
}
