/*
 * LUXEL - life stages and states of a creature.
 *
 * States are sequences of discrete phases of fixed duration (no channel mixer): Creature
 * counts the time, sets the pose for each phase and draws accessories (Zzz, bowl, bubbles,
 * halo ...) into the buffer. This way it is known when the image will next change
 * (Creature::nextChangeMs).
 */
#ifndef LUXEL_STATES_H
#define LUXEL_STATES_H

#include <stdint.h>

namespace luxel {

enum class LifeStage : uint8_t { Egg = 0, Baby, Child, Teen, Adult, Senior, Count };

// Normal = animation according to setAnimation/setMovementSpeed. Stage Egg: Normal = egg
// stands (selection), Lying = egg lies there and wobbles, Hatching = hatching.
enum class PetState : uint8_t {
    Normal = 0,
    Lying,
    Sick,
    Tired,
    Bored,
    Hungry,
    Sleeping,
    FallingAsleep,
    WakingUp,
    Eating,
    HeadShake,
    Happy,
    TakingPill,
    Bathing,
    Evolving,
    Hatching,
    Dead,
    Ascending,  // flight into the sky
    Angel,      // hovers
    Dirty,      // soiled: grimy tint, dirt spots, stink lines and flies
    Ghost,      // bad ending: pale, hovering, fading into a wisp below
    Count
};

// Food (Eating: in the bowl, Hungry: in the thought bubble).
enum class Food : uint8_t { Fish = 0, Bone, Cake, OwlFish, Count };  // OwlFish: the owl's own (yellow) fish

struct StateDef {
    uint8_t phases;
    uint16_t phaseMs;
    bool loop;  // false: run through once, last phase stays
};

const StateDef& stateDef(PetState s);

}  // namespace luxel

#endif /* LUXEL_STATES_H */
