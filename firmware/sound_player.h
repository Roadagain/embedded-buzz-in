#pragma once

namespace sound_player {
void begin();
void poll();
void press();
void correct();
void wrong();
void schedulePromotion(bool hasNext);
void cancelPromotion();
}
