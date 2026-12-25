#include "ModelFiles.h"

#include <algorithm>

#include "DataPaths.h"

namespace
{
    /**
     * The textures a shape's lighting shader names, null for a shape shaded by anything else.
     */
    RE::BSTextureSet* getTextureSet(RE::BSGeometry& geometry)
    {
        const auto property = geometry.GetRuntimeData().properties[1].get();
        const auto rtti = property ? property->GetRTTI() : nullptr;
        if (!rtti || std::string_view(rtti->GetName()) != "BSLightingShaderProperty") {
            return nullptr;
        }
        const auto material = static_cast<RE::BSShaderProperty*>(property)->material;
        if (!material || material->GetType() != RE::BSShaderMaterial::Type::kLighting) {
            return nullptr;
        }
        return static_cast<RE::BSLightingShaderMaterialBase*>(material)->textureSet.get();
    }
}

namespace f4cf::game
{
    /**
     * Whether the game finds a file, loose or in an archive it has loaded, by its path from the Data folder
     * (`dataPath`). It asks the archives' index and the disk: keep the answer of a path asked for often. Not for a texture,
     * which it finds only loose: `textureExists`.
     */
    bool dataFileExists(const std::string& path)
    {
        return !path.empty() && RE::BSResource::Exists(path.c_str());
    }

    /**
     * Whether the game has a texture, loose or in an archive, by its path from the Data folder. A texture archive's index is
     * not the one `BSResource::Exists` asks, so the game loads the texture, or has it loaded: for a missing one it gives its
     * default normal map, which is what draws purple. Meant for what a loaded model names. Game thread only.
     */
    bool textureExists(const std::string& path)
    {
        if (path.empty() || dataFileExists(path)) {
            return !path.empty();
        }
        RE::NiPointer<RE::NiTexture> texture;
        RE::BSShaderManager::GetTexture(path.c_str(), true, texture, false, false, false);
        return texture && !texture->GetName().starts_with("DefaultTexture");
    }

    /**
     * The model a base record names, as it lies in the world for an armor, from the Data folder; empty for one with
     * none, as an NPC, whose race has it.
     */
    std::string getModelPath(RE::TESBoundObject& base)
    {
        const auto biped = RE::TESBipedModelForm::GetFormAsBipedModel(&base);
        const auto model = biped ? biped->GetWorldTESModel(RE::SEX::kMale) : base.As<RE::TESModel>();
        const auto path = model ? model->GetModel() : nullptr;
        return path ? dataPath("Meshes", path) : std::string();
    }

    /**
     * The textures a loaded model's shapes name, each once, from the Data folder: what its materials and texture swaps
     * gave it, whether the game has the files or not.
     */
    std::vector<std::string> getTexturePaths(RE::NiAVObject* model)
    {
        std::vector<std::string> paths;
        if (!model) {
            return paths;
        }
        RE::BSVisit::TraverseScenegraphGeometries(model, [&](RE::BSGeometry* geometry) {
            const auto textures = getTextureSet(*geometry);
            for (int type = 0; textures && type < static_cast<int>(RE::BSShaderProperty::TextureTypeEnum::kTotal); ++type) {
                const auto name = textures->GetTextureFilename(static_cast<RE::BSShaderProperty::TextureTypeEnum>(type));
                auto path = name ? dataPath("Textures", name) : std::string();
                if (!path.empty() && !std::ranges::contains(paths, path)) {
                    paths.push_back(std::move(path));
                }
            }
            return RE::BSVisit::BSVisitControl::kContinue;
        });
        return paths;
    }
}
