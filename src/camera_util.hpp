#pragma once

#if defined(_WIN32)
#ifndef NOGDI
#define NOGDI
#endif
#ifndef NOUSER
#define NOUSER
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#endif

#include "raymath.h"

namespace viewer {

// Build a Yaw/Pitch rotation with selectable multiplication order.
// Column-major: rightmost matrix applies first.
// swapOrder = false -> pitch then yaw   (Ry * Rx)
// swapOrder = true  -> yaw then pitch   (Rx * Ry)
Matrix BuildRotation(float yawDeg, float pitchDeg, bool swapOrder);

} // namespace viewer
