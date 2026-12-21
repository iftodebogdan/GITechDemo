/*=============================================================================
 * This file is part of the "GITechDemo" application
 * Copyright (C) Iftode Bogdan-Marius <iftode.bogdan@gmail.com>
 *
 *      File:   PBRMaterial.cpp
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

#include "stdafx.h"

#include <Synesthesia3D/Renderer.h>
#include <Synesthesia3D/ResourceManager.h>
using namespace Synesthesia3D;

#include "PBRMaterial.h"

namespace GITechDemoApp
{
    PBRMaterial::PBRMaterial(const char* const folderName)
        : RenderResource(folderName, RES_PBR_MATERIAL)
    {
        for (unsigned int i = 0; i < PBRTT_MAX; i++)
        {
            arrTexture[i] = nullptr;
        }
    }

    PBRMaterial::~PBRMaterial()
    {
        Free();
    }

    const bool PBRMaterial::Init()
    {
        Renderer* RenderContext = Renderer::GetInstance();
        ResourceManager* ResMgr = RenderContext ? RenderContext->GetResourceManager() : nullptr;

        if (!RenderContext || !ResMgr)
            return false;

        if (RenderResource::Init())
        {
            arrTexture[PBRTT_ALBEDO]     = new Texture(("models/pbr-test/textures/" + szDesc + "/albedo.s3dtex").c_str());
            arrTexture[PBRTT_NORMAL]     = new Texture(("models/pbr-test/textures/" + szDesc + "/normal.s3dtex").c_str());
            arrTexture[PBRTT_ROUGHNESS]  = new Texture(("models/pbr-test/textures/" + szDesc + "/roughness.s3dtex").c_str());
            arrTexture[PBRTT_MATERIAL]   = new Texture(("models/pbr-test/textures/" + szDesc + "/metallic.s3dtex").c_str());

            // Other free threads might pick up the above textures for
            // initialization before we get a chance to do it from here.
            for (unsigned int i = 0; i < PBRTT_MAX; i++)
            {
                arrTexture[i]->Init();
            }

            bIsInitialized = true;
            return true;
        }

        return false;
    }

    void PBRMaterial::Free()
    {
        if (!bIsInitialized)
            return;

        RenderResource::Free();

        // The renderer may already be gone (when the material is destroyed at exit),
        // in which case the textures skip freeing, but they are still ours to delete
        for (unsigned int i = 0; i < PBRTT_MAX; i++)
        {
            arrTexture[i]->Free();
            delete arrTexture[i];
            arrTexture[i] = nullptr;
        }
    }
}
