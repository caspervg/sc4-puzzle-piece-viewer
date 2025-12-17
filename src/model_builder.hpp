#pragma once

#include <optional>
#include <functional>
#include <vector>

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

#include "DBPFReader.h"
#include "S3DReader.h"
#include "raylib.h"

namespace viewer {

struct LoadedModel {
    Model model{};
    std::vector<Texture2D> textures;
    std::vector<Shader> shaders; // any dynamic shaders we create (UV, alpha-test)
};

std::optional<LoadedModel> BuildModelFromRecord(const S3D::Record& record,
                                                DBPF::Tgi tgi,
                                                const DBPF::Reader& reader,
                                                bool previewMode,
                                                bool nightMode,
                                                bool nightOverlay,
                                                float rotationDegrees,
                                                std::function<std::optional<FSH::Record>(uint32_t inst, uint32_t group)> extraTextureLookup = {});

void ReleaseLoadedModel(std::optional<LoadedModel>& handle);

} // namespace viewer
