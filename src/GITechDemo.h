/*=============================================================================
 * This file is part of the "GITechDemo" application
 * Copyright (C) Iftode Bogdan-Marius <iftode.bogdan@gmail.com>
 *
 *      File:   GITechDemo.h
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

#ifndef GITECHDEMO_H_
#define GITECHDEMO_H_

#include <SynesthesiaCore/app/App.h>
#include <SynesthesiaCore/modules/ImGuiModule.h>
#include <SynesthesiaCore/modules/ProfilerModule.h>
#include <SynesthesiaCore/modules/FlyCameraModule.h>
using namespace SynesthesiaCore;

namespace GITechDemoApp
{
    class GITechDemo : public App
    {
    public:
        GITechDemo();
        ~GITechDemo();

        ImGuiModule& GetImGui() { return m_tImGui; }
        ProfilerModule& GetProfiler() { return m_tProfiler; }

    protected:
        bool OnInit() override;
        void OnLoadResources() override;
        void OnUpdate(const float fDeltaTime) override;
        void OnDraw() override;
        void OnRelease() override;

    private:
        ImGuiModule     m_tImGui    { *this };
        ProfilerModule  m_tProfiler { *this, m_tImGui };
        FlyCameraModule m_tCamera   { *this };
    };
}
#endif
