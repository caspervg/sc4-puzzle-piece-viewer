#pragma once

#if defined(_WIN32)
#ifndef NOGDI
#define NOGDI
#endif
#ifndef NOUSER
#define NOUSER
#endif
#ifndef MMNOSOUND
#define MMNOSOUND
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#endif

#include "raylib.h"

namespace viewer {

struct ViewTarget {
    RenderTexture2D rt{};
    int width = 0;
    int height = 0;
};

bool EnsureViewTarget(ViewTarget& target, int width, int height);
void ReleaseViewTarget(ViewTarget& target);

} // namespace viewer
