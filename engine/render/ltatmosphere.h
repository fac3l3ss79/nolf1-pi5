#pragma once

// Authored vertical fog parameters. The exact legacy blend equation is not
// available; GLES integrates a linear height-density profile along the ray.
struct LTVerticalFog
{
    bool enabled = false;
    float minY = 0, maxY = 1300;
    float low = 0.5f, high = 0;
    float densityDistance = 1800, maxOpacity = 120.0f / 255.0f;
};
