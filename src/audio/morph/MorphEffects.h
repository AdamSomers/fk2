#pragma once

#include "MorphEffect.h"

/** Every effect the mixer offers, in menu order. The first is the plain fade. */
std::vector<MorphEffectPtr> createMorphEffects();

// Blend
MorphEffectPtr makeShape();
MorphEffectPtr makeGlide();
// Chop
MorphEffectPtr makeSplice();
MorphEffectPtr makeRatchet();
MorphEffectPtr makeElastic();
// Granular
MorphEffectPtr makeSwarm();
MorphEffectPtr makeMosaic();
MorphEffectPtr makeWavesets();
// Spectral
MorphEffectPtr makeWeave();
MorphEffectPtr makeStairs();
MorphEffectPtr makeShatter();
MorphEffectPtr makeFreeze();
MorphEffectPtr makeBodySwap();
// Modulation
MorphEffectPtr makeCollide();
MorphEffectPtr makeResonate();
