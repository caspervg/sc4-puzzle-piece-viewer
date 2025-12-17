#include "model_builder.hpp"

#include <cstring>
#include <functional>
#include <print>

#include "s3d_mesh_builder.hpp"
#include "texture_loader.hpp"

namespace viewer {

std::optional<LoadedModel> BuildModelFromRecord(const S3D::Record& record,
                                                const DBPF::Tgi tgi,
                                                const DBPF::Reader& reader,
                                                bool previewMode,
                                                bool nightMode,
                                                bool nightOverlay,
                                                float rotationDegrees,
                                                std::function<std::optional<FSH::Record>(uint32_t inst, uint32_t group)> extraTextureLookup) {
    if (record.animation.animatedMeshes.empty() &&
        record.vertexBuffers.empty()) {
        return std::nullopt;
    }

    const auto meshSources = CollectMeshSources(record);
    if (meshSources.empty()) {
        return std::nullopt;
    }

    const Vector3 center = CalculateModelCenter(record);
    const auto meshCount = static_cast<int>(meshSources.size());

    Model model{};
    model.transform = MatrixRotateY(DEG2RAD * rotationDegrees);
    model.meshes = static_cast<Mesh*>(MemAlloc(sizeof(Mesh) * meshCount));
    model.materials = static_cast<Material*>(MemAlloc(sizeof(Material) * meshCount));
    model.meshMaterial = static_cast<int*>(MemAlloc(sizeof(int) * meshCount));
    if (!model.meshes || !model.materials || !model.meshMaterial) {
        if (model.meshes) {
            MemFree(model.meshes);
        }
        if (model.materials) {
            MemFree(model.materials);
        }
        if (model.meshMaterial) {
            MemFree(model.meshMaterial);
        }
        return std::nullopt;
    }

    std::memset(model.meshes, 0, sizeof(Mesh) * meshCount);
    std::memset(model.materials, 0, sizeof(Material) * meshCount);
    std::memset(model.meshMaterial, 0, sizeof(int) * meshCount);

    std::vector<Texture2D> loadedTextures;
    loadedTextures.reserve(meshSources.size());

    auto builtCount = 0;
    const auto cleanup = [&]() {
        model.meshCount = builtCount;
        model.materialCount = builtCount;
        if (builtCount > 0) {
            UnloadModel(model);
        }
        else {
            MemFree(model.meshes);
            MemFree(model.materials);
            MemFree(model.meshMaterial);
        }
        for (const auto& texture : loadedTextures) {
            if (texture.id != 0) {
                UnloadTexture(texture);
            }
        }
    };

    for (size_t i = 0; i < meshSources.size(); ++i) {
        Mesh mesh{};
        const float yLift = center.y - record.bbMin.y;
        const bool preserveSpace = previewMode; // keep original positioning for preview
        if (!BuildMeshFromSource(meshSources[i], center, yLift, mesh, preserveSpace)) {
            cleanup();
            return std::nullopt;
        }

        model.meshes[builtCount] = mesh;
        model.meshMaterial[builtCount] = builtCount;

        Material material = LoadMaterialDefault();
        const auto* matInfo = meshSources[i].material;

        if (matInfo) {
            for (const auto& texInfo : matInfo->textures) {
                if (auto texture = LoadTextureForMaterial(reader, tgi, texInfo.textureID, nightMode, nightOverlay, extraTextureLookup)) {
                    // Inspired by S3DTexturesHolder: clamp + linear filtering works best
                    // for previewing sprite LODs. Respect material flags when not previewing.
                    if (previewMode) {
                        SetTextureWrap(*texture, TEXTURE_WRAP_CLAMP);
                        SetTextureFilter(*texture, TEXTURE_FILTER_BILINEAR);
                    }
                    else {
                        const int wrapMode = (texInfo.wrapS == 1 || texInfo.wrapT == 1)
                                                 ? TEXTURE_WRAP_CLAMP
                                                 : TEXTURE_WRAP_REPEAT;
                        SetTextureWrap(*texture, wrapMode);
                        const int filter = texInfo.minFilter > 0
                                               ? TEXTURE_FILTER_BILINEAR
                                               : TEXTURE_FILTER_POINT;
                        SetTextureFilter(*texture, filter);
                    }

                    loadedTextures.push_back(*texture);
                    Texture2D& storedTexture = loadedTextures.back();
                    SetMaterialTexture(&material,
                                       MATERIAL_MAP_DIFFUSE,
                                       storedTexture);
                    break;
                }
                else {
                    std::println("Could not load texture for material {}", texInfo.textureID);
                }
            }
        }

        model.materials[builtCount] = material;
        ++builtCount;
    }

    model.meshCount = builtCount;
    model.materialCount = builtCount;

    LoadedModel loaded;
    loaded.model = model;
    loaded.textures = std::move(loadedTextures);

    // Collect any alpha shaders assigned to materials for cleanup
    for (int mi = 0; mi < model.materialCount; ++mi) {
        Shader sh = model.materials[mi].shader;
        if (sh.id != 0) {
            // Avoid pushing duplicates: simple linear dedup by id
            bool seen = false;
            for (const auto& s : loaded.shaders) {
                if (s.id == sh.id) {
                    seen = true;
                    break;
                }
            }
            if (!seen)
                loaded.shaders.push_back(sh);
        }
    }
    return loaded;
}

void ReleaseLoadedModel(std::optional<LoadedModel>& handle) {
    if (!handle) {
        return;
    }
    for (auto& texture : handle->textures) {
        if (texture.id != 0) {
            UnloadTexture(texture);
        }
    }
    for (auto& sh : handle->shaders) {
        if (sh.id != 0)
            UnloadShader(sh);
    }
    UnloadModel(handle->model);
    handle.reset();
}

} // namespace viewer
