#include "MorphEffects.h"

namespace
{
struct Fade : MorphEffect
{
    Fade() : MorphEffect({ "Fade", "Blend", "Only the levels change", { { "", 0.5f }, { "", 0.5f } } }) {}
    void process(const MorphContext&, const MorphOutput&) override {}  // MorphRack passes both decks through
};
}

std::vector<MorphEffectPtr> createMorphEffects()
{
    std::vector<MorphEffectPtr> effects;
    effects.push_back(std::make_unique<Fade>());  // has to stay first
    effects.push_back(makeShape());
    effects.push_back(makeGlide());

    effects.push_back(makeSplice());
    effects.push_back(makeRatchet());
    effects.push_back(makeElastic());

    effects.push_back(makeSwarm());
    effects.push_back(makeMosaic());
    effects.push_back(makeWavesets());

    effects.push_back(makeWeave());
    effects.push_back(makeStairs());
    effects.push_back(makeShatter());
    effects.push_back(makeFreeze());
    effects.push_back(makeBodySwap());

    effects.push_back(makeCollide());
    effects.push_back(makeResonate());
    return effects;
}
