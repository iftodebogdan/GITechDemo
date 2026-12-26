#pragma once

#include "FrameworkTypes.h"

namespace GITechDemoApp
{
    // A set of textures (albedo, normal, roughness and metallic) describing a physically based material
    class PBRMaterial : public RenderResource
    {
    public:
        // The application's own resource type, defined on top of the framework's
        static const ResourceType RES_PBR_MATERIAL = RES_CLIENT_BEGIN;

        enum PBRTextureType
        {
            PBRTT_ALBEDO = 0,
            PBRTT_NORMAL,
            PBRTT_ROUGHNESS,
            PBRTT_MATERIAL,
            PBRTT_MAX
        };

        PBRMaterial(const char* const folderName);
        ~PBRMaterial();

        const char* GetResourceTypeName() const { return "PBR material"; }

        Synesthesia3D::Texture* const GetTexture(const PBRTextureType type) const { assert(type < PBRTT_MAX); return arrTexture[type]->GetTexture(); }
        const Synesthesia3D::Handle<Synesthesia3D::Texture> GetTextureHandle(const PBRTextureType type) const { assert(type < PBRTT_MAX); return arrTexture[type]->GetHandle(); }

        const bool Init();
        void Free();

    protected:
        void operator= (const PBRMaterial& lhs) { assert(0); }

        Texture*        arrTexture[PBRTT_MAX];
    };
}
