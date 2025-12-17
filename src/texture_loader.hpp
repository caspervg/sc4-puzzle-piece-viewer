#pragma once

#include <cstdint>
#include <optional>
#include <functional>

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
#include "FSHReader.h"
#include "raylib.h"

namespace viewer {

std::optional<Texture2D> LoadTextureForMaterial(const DBPF::Reader& reader,
                                                DBPF::Tgi tgi,
                                                uint32_t textureId,
                                                bool nightMode,
                                                bool nightOverlay,
                                                std::function<std::optional<FSH::Record>(uint32_t inst, uint32_t group)> extraLookup = {});

} // namespace viewer
