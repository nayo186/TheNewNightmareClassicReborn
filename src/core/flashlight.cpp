#include "flashlight.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kFocal = 128.0f;  // 160 / tan(1.7921 / 2): +0xD4 of the light
constexpr float kNearest = 25.0f;

} // namespace

FlashlightShape flashlightShape(uint8_t handFlags)
{
    FlashlightShape shape;
    shape.reach = (handFlags & 2) != 0 ? 1875.0f : 625.0f;
    shape.coneSquared = (handFlags & 1) != 0 ? 1250.0f : 10000.0f;
    return shape;
}

float flashlightStrength(const float place[3], const float aim[3], const float point[3], const FlashlightShape& shape)
{
    const float away[3] = { point[0] - place[0], point[1] - place[1], point[2] - place[2] };
    const float depth = away[0] * aim[0] + away[1] * aim[1] + away[2] * aim[2];
    if (depth <= kNearest || depth >= shape.reach)
        return 0.0f;
    const float side[3] = { away[0] - depth * aim[0], away[1] - depth * aim[1], away[2] - depth * aim[2] };
    const float offset = std::sqrt(side[0] * side[0] + side[1] * side[1] + side[2] * side[2]) * kFocal / depth;
    return std::clamp(2.0f * (1.0f - offset * offset / shape.coneSquared - depth / shape.reach), 0.0f, 1.0f);
}
