#pragma once

// The flashlight's beam, as the game lights with it (a light of type 1,
// FUN_00419d40 makes it, FUN_0041b100 lights with it): a cone from where
// the flashlight is, along where it points. The shaders do the same
// (platform/shaders/flashlight.sh).

#include <cstdint>

// How far the beam reaches (cm) and how wide its cone is (the square of the
// offset at its edge, at its focal of 128): set by the flags of the left
// hand's HAND (+0x15) as it is taken (FUN_0044948d): 2, the blue lens
// (0x505730): 1875 cm, else 625 (0x4BD648, 0x4BD644); 1, the metal cover
// (0x505731): 1250, a narrow beam, else 10000 (0x4BD640, 0x4BD63C)
struct FlashlightShape {
    float reach = 625.0f;
    float coneSquared = 10000.0f;
};

// The shape of the beam of a hand with those flags
FlashlightShape flashlightShape(uint8_t handFlags);

// The usual one (the flashlight, hand1)
constexpr float kFlashlightReach = 625.0f;

// How much the beam lights a point (0..1): only ahead of it (25 cm on),
// inside its cone (an offset of 100 at its focal of 128, about 38 degrees,
// the usual one) and weaker to the edge and farther away. place, point: in
// the world; aim: a unit vector
float flashlightStrength(const float place[3], const float aim[3], const float point[3],
                         const FlashlightShape& shape = FlashlightShape());
