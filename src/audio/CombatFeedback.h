#pragma once
#include "combat/DefenseRules.h"

namespace CombatFeedback {
// Original one-shot impact effects on Windows; portable visual feedback is
// independent of audio availability. Respects the game's mute/volume.
void Play(DefenseCueGrade grade);
}
