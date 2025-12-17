#pragma once

#include <cstdint>
#include <span>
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

#include "S3DReader.h"
#include "raylib.h"
#include "raymath.h"

namespace viewer {

struct MeshSource {
    const S3D::VertexBuffer* vertexBuffer = nullptr;
    const S3D::IndexBuffer* indexBuffer = nullptr;
    const S3D::PrimitiveBlock* primitiveBlock = nullptr;
    const S3D::Material* material = nullptr;
};

Vector3 CalculateModelCenter(const S3D::Record& record);
std::vector<MeshSource> CollectMeshSources(const S3D::Record& record);
std::vector<uint16_t> ExpandPrimitives(const S3D::PrimitiveBlock& primitives,
                                       std::span<const uint16_t> source);
bool BuildMeshFromSource(const MeshSource& source,
                         const Vector3& center,
                         float yLift,
                         Mesh& mesh,
                         bool preserveOriginalSpace = false);

} // namespace viewer
