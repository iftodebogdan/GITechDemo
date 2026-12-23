/*=============================================================================
 * This file is part of the "GITechDemo" application
 * Copyright (C) Iftode Bogdan-Marius <iftode.bogdan@gmail.com>
 *
 *      File:   GITDCameraModule.cpp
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

#include <SynesthesiaCore/modules/ImGuiModule.h>
using namespace SynesthesiaCore;

#include "modules/GITDCameraModule.h"
#include "AppResources.h"
using namespace GITechDemoApp;

GITDCameraModule::GITDCameraModule(App& app, const ImGuiModule& imgui)
    : FlyCameraModule(app)
    , m_rImGui(imgui)
    , m_tNoise(1, 0.05f, 1.f, *(int*)("GITD") /*(int)time(NULL)*/)
    , m_fIdleTime(0.f)
    , m_fAnimationTime(0.f)
{
    DependsOn(imgui);
}

bool GITDCameraModule::Init()
{
    if (!FlyCameraModule::Init())
        return false;

    SetPosition(Vec3f(-828.031738f, -651.508972f, -100.693771f));
    Matrix44f cameraRot;
    cameraRot.set(
         0.524057686f,   0.0577781796f, 0.849711359f,   0.f,
        -0.155855492f,   0.987355292f,  0.0289840195f,  0.f,
        -0.837296307f,  -0.147619948f,  0.526430249f,   0.f,
         0.f,            0.f,           0.f,            1.f
    );
    SetRotation(cameraRot);

    return true;
}

void GITDCameraModule::Update(const float fDeltaTime)
{
    FlyCameraModule::Update(fDeltaTime);

    if (!RenderConfig::Camera::Animation)
        return;

    if (IsUserInControl())
    {
        m_fIdleTime = 0.f;
        return;
    }

    m_fIdleTime += fDeltaTime;
    if (m_fIdleTime > RenderConfig::Camera::AnimationTimeout)
        Animate(fDeltaTime);
}

bool GITDCameraModule::AcceptsInput() const
{
    return !m_rImGui.HasFocus();
}

void GITDCameraModule::Animate(const float fDeltaTime)
{
    m_fAnimationTime += fDeltaTime;
    Vec3f perlinPos(
        m_tNoise.Get(m_fAnimationTime, 0.f),
        m_tNoise.Get(0.f, m_fAnimationTime),
        m_tNoise.Get(m_fAnimationTime, m_fAnimationTime));

    perlinPos[0] = (perlinPos[0] + 1.f) / 2.f;
    perlinPos[1] = (perlinPos[1] + 1.f) / 2.f;
    perlinPos[2] = (perlinPos[2] + 1.f) / 2.f;

    // Wrap around to 0.f when reaching 1.f
    perlinPos[0] = perlinPos[0] - floor(perlinPos[0]);
    perlinPos[1] = perlinPos[1] - floor(perlinPos[1]);
    perlinPos[2] = perlinPos[2] - floor(perlinPos[2]);

    const Vec3f cameraPos = -Vec3f(
        ((RenderConfig::Scene::WorldSpaceAABB.getMax()[0] - RenderConfig::Scene::WorldSpaceAABB.getMin()[0]) * perlinPos[0] + RenderConfig::Scene::WorldSpaceAABB.getMin()[0]) * 1.5f,
        ((RenderConfig::Scene::WorldSpaceAABB.getMax()[1] - RenderConfig::Scene::WorldSpaceAABB.getMin()[1]) * (perlinPos[1] - 0.15f) + RenderConfig::Scene::WorldSpaceAABB.getMin()[1]),
        ((RenderConfig::Scene::WorldSpaceAABB.getMax()[2] - RenderConfig::Scene::WorldSpaceAABB.getMin()[2]) * perlinPos[2] + RenderConfig::Scene::WorldSpaceAABB.getMin()[2]) * 0.9f
        );
    SetPosition(cameraPos);

    Vec3f lookAtPos = RenderConfig::DirectionalLight::LightDir[0] * 1500.f;
    lookAtPos[1] = gmtl::Math::Max(((RenderConfig::Scene::WorldSpaceAABB.getMax()[1] - RenderConfig::Scene::WorldSpaceAABB.getMin()[1]) / 1.75f + RenderConfig::Scene::WorldSpaceAABB.getMin()[1]) / 1.75f, -cameraPos[1]);

    Vec3f zAxis = makeNormal(Vec3f(lookAtPos + cameraPos));
    Vec3f upVec = Vec3f(0.f, 1.f, 0.f);
    Vec3f xAxis = makeNormal(makeCross(upVec, zAxis));
    Vec3f yAxis = makeCross(zAxis, xAxis);
    upVec = yAxis;
    Matrix44f cameraRot;
    cameraRot.set(
        xAxis[0], xAxis[1], xAxis[2], 0.f,
        yAxis[0], yAxis[1], yAxis[2], 0.f,
        zAxis[0], zAxis[1], zAxis[2], 0.f,
        0.f, 0.f, 0.f, 1.f
        );
    SetRotation(cameraRot);
}
