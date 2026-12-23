/*=============================================================================
 * This file is part of the "GITechDemo" application
 * Copyright (C) Iftode Bogdan-Marius <iftode.bogdan@gmail.com>
 *
 *      File:   GITDCameraModule.h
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

#ifndef GITD_CAMERA_MODULE_H_
#define GITD_CAMERA_MODULE_H_

#include <SynesthesiaCore/modules/FlyCameraModule.h>
#include <SynesthesiaCore/utils/PerlinNoise.h>

namespace SynesthesiaCore
{
    class ImGuiModule;
}

namespace GITechDemoApp
{
    // The demo's camera. It leaves the user's input to the UI while that has the focus,
    // and flies through the scene by itself after the user has been idle for a while.
    class GITDCameraModule : public SynesthesiaCore::FlyCameraModule
    {
    public:
        GITDCameraModule(SynesthesiaCore::App& app, const SynesthesiaCore::ImGuiModule& imgui);

    protected:
        bool Init() override;
        void Update(const float fDeltaTime) override;
        bool AcceptsInput() const override;

    private:
        void Animate(const float fDeltaTime);

        const SynesthesiaCore::ImGuiModule& m_rImGui;

        SynesthesiaCore::Perlin m_tNoise;
        float m_fIdleTime;
        float m_fAnimationTime;
    };
}

#endif // GITD_CAMERA_MODULE_H_
