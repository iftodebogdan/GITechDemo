/*=============================================================================
 * This file is part of the "GITechDemo" application
 * Copyright (C) Iftode Bogdan-Marius <iftode.bogdan@gmail.com>
 *
 *      File:   PBRMaterial.h
 *      Author: Bogdan Iftode
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
=============================================================================*/

#ifndef PBR_MATERIAL_H_
#define PBR_MATERIAL_H_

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
        const unsigned int GetTextureIndex(const PBRTextureType type) const { assert(type < PBRTT_MAX); return arrTexture[type]->GetTextureIndex(); }

        const bool Init();
        void Free();

    protected:
        void operator= (const PBRMaterial& lhs) { assert(0); }

        Texture*        arrTexture[PBRTT_MAX];
    };
}

#endif // PBR_MATERIAL_H_
