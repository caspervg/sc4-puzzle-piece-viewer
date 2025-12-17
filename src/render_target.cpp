#include "render_target.hpp"

#include <algorithm>

namespace viewer {

bool EnsureViewTarget(ViewTarget& target, int width, int height) {
    width = std::max(width, 1);
    height = std::max(height, 1);
    if (target.rt.id != 0 && target.width == width && target.height == height) {
        return true;
    }

    ReleaseViewTarget(target);
    target.rt = LoadRenderTexture(width, height);
    if (target.rt.id == 0) {
        return false;
    }
    SetTextureFilter(target.rt.texture, TEXTURE_FILTER_BILINEAR);
    target.width = width;
    target.height = height;
    return true;
}

void ReleaseViewTarget(ViewTarget& target) {
    if (target.rt.id != 0) {
        UnloadRenderTexture(target.rt);
        target.rt = RenderTexture2D{};
        target.width = 0;
        target.height = 0;
    }
}

} // namespace viewer
