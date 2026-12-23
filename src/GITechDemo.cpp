/*=============================================================================
 * This file is part of the "GITechDemo" application
 * Copyright (C) Iftode Bogdan-Marius <iftode.bogdan@gmail.com>
 *
 *      File:   GITechDemo.cpp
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

#include <unordered_set>

#include <imgui.h>
#include <imgui_internal.h>

#include <Synesthesia3D/Renderer.h>
#include <Synesthesia3D/RenderTarget.h>
using namespace Synesthesia3D;

#include "GITechDemo.h"
#include "AppResources.h"
#include "RenderScheme.h"
#include <SynesthesiaCore/PerlinNoise.h>
#include "FrameworkTypes.h"
#include "SkyPass.h"
#include "UIPass.h"
using namespace GITechDemoApp;

CREATE_APP(GITechDemo)

namespace GITechDemoApp
{
    SynesthesiaCore::Perlin PerlinNoise(1, 0.05f, 1.f, *(int*)("GITD") /*(int)time(NULL)*/);

    extern SkyPass SKY_PASS;
    extern UIPass UI_PASS;
}

// The half-pixel offset fix in Utils.hlsli needs the size of whatever is being rendered to
static void OnChangeActiveRenderTarget(SynesthesiaCore::RenderTarget* const pNewTarget, SynesthesiaCore::RenderTarget* const /*pOldTarget*/)
{
    const Vec2i size = pNewTarget ? pNewTarget->GetRenderTarget()->GetSize() : Renderer::GetInstance()->GetDisplayResolution();
    HLSL::UtilsParams->RenderTargetInvSize = Vec2f(1.f / size[0], 1.f / size[1]);
}

GITechDemo::GITechDemo()
    : RenderApp()
{

}

GITechDemo::~GITechDemo()
{

}

bool GITechDemo::OnInit()
{
    RenderTarget::SetOnChangeActiveRenderTarget(OnChangeActiveRenderTarget);

    // Set initial camera position
    m_tCamera.SetPosition(Vec3f(-828.031738f, -651.508972f, -100.693771f));
    Matrix44f cameraRot;
    cameraRot.set(
         0.524057686f,   0.0577781796f, 0.849711359f,   0.f,
        -0.155855492f,   0.987355292f,  0.0289840195f,  0.f,
        -0.837296307f,  -0.147619948f,  0.526430249f,   0.f,
         0.f,            0.f,           0.f,            1.f
    );
    m_tCamera.SetRotation(cameraRot);

    m_tCamera.Init(*m_pInputManager);

    HLSL::FrameParams->ViewProjMat = MAT_IDENTITY44F;

    // Double check that we don't have any hash collisions in the render pass names
    std::unordered_set<unsigned int> passNameHashSet;
    auto traversePasses = [&passNameHashSet](auto&& traversePasses, RenderPass* renderPass) -> void {
        auto& result = passNameHashSet.insert(renderPass->GetPassNameHash());
        assert(result.second == true); // hash collision!
        for (RenderPass* subRenderPass : renderPass->GetSubpasses())
            traversePasses(traversePasses, subRenderPass);
    };
    traversePasses(traversePasses, &RenderScheme::GetRootPass());

    return true;
}

void GITechDemo::OnRelease()
{
    m_tCamera.Release();
    RenderScheme::ReleaseResources();
}

void GITechDemo::OnLoadResources()
{
    RenderScheme::AllocateResources();
}

void GITechDemo::OnUpdate(const float fDeltaTime)
{
    const bool bUserControlsCamera = m_tCamera.Update(GetViewportSize(), !IsUIInFocus());

    // Animate camera
    if (RenderConfig::Camera::Animation)
    {
        static float lastInput = 0.f;
        if (!bUserControlsCamera)
        {
            lastInput += fDeltaTime;
            if (lastInput > RenderConfig::Camera::AnimationTimeout)
            {
                static float time = 0.f;
                time += fDeltaTime;
                Vec3f perlinPos(
                    PerlinNoise.Get(time, 0.f),
                    PerlinNoise.Get(0.f, time),
                    PerlinNoise.Get(time, time));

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
                m_tCamera.SetPosition(cameraPos);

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
                m_tCamera.SetRotation(cameraRot);
            }
        }
        else
            lastInput = 0.f;
    }

    // Animate directional light using Perlin Noise
    if (RenderConfig::DirectionalLight::Animation)
    {
        static float time = 0.f;
        time += fDeltaTime;
        float noiseX = PerlinNoise.Get(time, 0);
        float noiseZ = PerlinNoise.Get(0, time);
        RenderConfig::DirectionalLight::LightDir[0] = noiseX;
        RenderConfig::DirectionalLight::LightDir[2] = noiseZ;
        RenderConfig::DirectionalLight::LightDir[1] = -1.f;
    }
    gmtl::normalize(RenderConfig::DirectionalLight::LightDir);

    HLSL::BRDFParams->LightDir = RenderConfig::DirectionalLight::LightDir;

#if 0
    // NaN at this position!
    f3LightDir.GetCurrentValue()[0] = 9.41706021e-05;
    f3LightDir.GetCurrentValue()[1] = -1.00000000;
    f3LightDir.GetCurrentValue()[2] = -0.000278121064;

    m_tCamera.SetPosition(Vec3f(545.252686f, -1660.33801f, -81.6245651f));

    Matrix44f nanRot;
    const float nanRotData[] = {
        -0.0230895355f, 0.260565788f,  0.965138495f,   0.f,
         0.0582327023f, 0.964119077f, -0.258897275f,   0.f,
        -0.998014688f,  0.0502296351f, -0.0374352485f, 0.f,
         0.f,           0.f,           0.f,            1.f
    };
    nanRot.set(nanRotData);
    m_tCamera.SetRotation(nanRot);
#endif

    HLSL::PostProcessingParams->ZNear = RenderConfig::Camera::ZNear;
    HLSL::PostProcessingParams->ZFar = RenderConfig::Camera::ZFar;

    // Precalculate some parts of the equation for reconstructing
    // linear depth from hyperbolic depth
    HLSL::PostProcessingParams->LinearDepthEquation = Vec2f(
        (float)RenderConfig::Camera::ZNear * (float)RenderConfig::Camera::ZFar / ((float)RenderConfig::Camera::ZNear - (float)RenderConfig::Camera::ZFar),
        (float)RenderConfig::Camera::ZFar / ((float)RenderConfig::Camera::ZFar - (float)RenderConfig::Camera::ZNear));

    // Calculate world matrix
    HLSL::FrameParams->WorldMat = makeTrans(Vec3f(0, 0, 0), Type2Type<Matrix44f>());

    // Calculate view matrix
    HLSL::BRDFParams->ViewMat = m_tCamera.GetViewMatrix();

    // Calculate projection matrix
    const Vec2i viewportSize = GetViewportSize();
    HLSL::FrameParams->ProjMat = m_tCamera.GetProjectionMatrix((float)viewportSize[0] / (float)viewportSize[1]);
    gmtl::invertFull(HLSL::FrameParams->InvProjMat, HLSL::FrameParams->ProjMat);

    // Calculate some composite matrices
    gmtl::invertFull(HLSL::BRDFParams->InvViewMat, HLSL::BRDFParams->ViewMat);
    HLSL::FrameParams->PrevViewProjMat = HLSL::FrameParams->ViewProjMat; // View-projection matrix from last frame
    HLSL::FrameParams->ViewProjMat = HLSL::FrameParams->ProjMat * HLSL::BRDFParams->ViewMat;
    HLSL::FrameParams->InvViewProjMat = HLSL::BRDFParams->InvViewMat * HLSL::FrameParams->InvProjMat;

    // For the first frame, set the last frame's view-projection matrix
    // to the current frame's view-projection matrix
    if (HLSL::FrameParams->PrevViewProjMat == MAT_IDENTITY44F)
        HLSL::FrameParams->PrevViewProjMat = HLSL::FrameParams->ViewProjMat;
}

void GITechDemo::OnDraw()
{
    RenderScheme::Draw();
}

void GITechDemo::OnInitUI(gainput::InputManager& inputManager)
{
    UI_PASS.SetupInput(&inputManager);
}

void GITechDemo::OnShutdownUI()
{
    ImGui::Shutdown();
}

void GITechDemo::OnDisplayModeChanged()
{
    UI_PASS.ResetFrametimeGraph();
}

const bool GITechDemo::OnUpdateUIInput()
{
    bool bUIHasFocus = IsUIInFocus();

    if (m_pInputManager)
    {
        const unsigned int maxButtonsDown = 32;
        gainput::DeviceButtonSpec buttonsDown[maxButtonsDown];
        const unsigned int reportedNumButtonsDown = (unsigned int)m_pInputManager->GetAnyButtonDown(buttonsDown, maxButtonsDown);

        // Ignore mouse axes, they're always active
        unsigned int numButtonsDown = reportedNumButtonsDown;
        for (unsigned int i = 0; i < reportedNumButtonsDown; i++)
        {
            if (m_pInputManager->GetDevice(buttonsDown[i].deviceId)->GetType() == gainput::InputDevice::DT_MOUSE)
            {
                if (buttonsDown[i].buttonId == gainput::MouseAxisX || buttonsDown[i].buttonId == gainput::MouseAxisY)
                {
                    numButtonsDown--;
                }
            }
        }

        if (numButtonsDown == 0)
        {
            if (bUIHasFocus)
            {
                if (!ImGui::IsAnyWindowHovered() && !ImGui::IsAnyItemActive())
                {
                    bUIHasFocus = false;
                }
            }
            else
            {
                if (ImGui::IsAnyWindowHovered() || ImGui::IsAnyItemActive())
                {
                    bUIHasFocus = true;
                }
            }
        }
    }

    if (const ImGuiWindow* const navWindow = ImGui::GetCurrentContext()->NavWindow)
    {
        if (const ImGuiWindow* const focusedRootWindow = navWindow->RootWindow)
        {
            if (focusedRootWindow->Flags & ImGuiWindowFlags_Modal)
            {
                bUIHasFocus = true;
            }
        }
    }

    return bUIHasFocus;
}
