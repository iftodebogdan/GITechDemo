#include "stdafx.h"

#include <Synesthesia3D/Renderer.h>
using namespace Synesthesia3D;

#include "GITechDemo.h"
#include "AppResources.h"
#include "RenderScheme.h"
#include <SynesthesiaFramework/app/CommandLine.h>
#include <SynesthesiaFramework/utils/PerlinNoise.h>
#include "FrameworkTypes.h"
#include "SkyPass.h"
using namespace GITechDemoApp;

App* SynesthesiaFramework::CreateApp()
{
    return new GITechDemo;
}

namespace GITechDemoApp
{
    SynesthesiaFramework::Perlin PerlinNoise(1, 0.05f, 1.f, *(int*)("GITD") /*(int)time(NULL)*/);

    extern SkyPass SKY_PASS;
}

GITechDemo::GITechDemo()
    : App({
        .WindowTitle = "GITechDemo",
        .ShowConsole = true,
        .KeepDisplayAwake = true,
        .ShowBuildInfo = true
    })
{

}

GITechDemo::~GITechDemo()
{

}

bool GITechDemo::OnInit()
{
    HLSL::FrameParams->ViewProjMat = glm::identity<glm::mat4>();

    m_tProfiler.SetRootPass(RenderScheme::GetRootPass());

    if (CommandLine::IsDeterministic())
    {
        // The grain turns the smallest difference in rounding into other noise
        RenderConfig::PostProcessing::FilmGrain::FilmGrainAmount = 0.f;
        // Graphics drivers choose different mips for it
        RenderConfig::GBuffer::DiffuseAnisotropy = 1;
    }

    if (CommandLine::Has("-light-direction"))
    {
        for (unsigned int i = 0; i < 3; i++)
            RenderConfig::DirectionalLight::LightDir[i] = CommandLine::GetFloat("-light-direction", i);
        RenderConfig::DirectionalLight::Animation = false;
    }

    return true;
}

void GITechDemo::OnRelease()
{
    RenderScheme::ReleaseResources();
}

void GITechDemo::OnLoadResources()
{
    RenderScheme::AllocateResources();
}

void GITechDemo::OnUpdate(const float fDeltaTime)
{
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
    RenderConfig::DirectionalLight::LightDir = glm::normalize(RenderConfig::DirectionalLight::LightDir);

    HLSL::BRDFParams->LightDir = RenderConfig::DirectionalLight::LightDir;

    HLSL::PostProcessingParams->ZNear = RenderConfig::Camera::ZNear;
    HLSL::PostProcessingParams->ZFar = RenderConfig::Camera::ZFar;

    // Precalculate some parts of the equation for reconstructing
    // linear depth from hyperbolic depth
    HLSL::PostProcessingParams->LinearDepthEquation = glm::vec2(
        (float)RenderConfig::Camera::ZNear * (float)RenderConfig::Camera::ZFar / ((float)RenderConfig::Camera::ZNear - (float)RenderConfig::Camera::ZFar),
        (float)RenderConfig::Camera::ZFar / ((float)RenderConfig::Camera::ZFar - (float)RenderConfig::Camera::ZNear));

    // Calculate world matrix
    HLSL::FrameParams->WorldMat = glm::identity<glm::mat4>();

    // Calculate view matrix
    HLSL::BRDFParams->ViewMat = m_tCamera.GetViewMatrix();

    // Calculate projection matrix
    HLSL::FrameParams->ProjMat = m_tCamera.GetProjectionMatrix(GetAspectRatio());
    HLSL::FrameParams->InvProjMat = glm::inverse(HLSL::FrameParams->ProjMat);

    // Calculate some composite matrices
    HLSL::BRDFParams->InvViewMat = glm::inverse(HLSL::BRDFParams->ViewMat);
    HLSL::FrameParams->PrevViewProjMat = HLSL::FrameParams->ViewProjMat; // View-projection matrix from last frame
    HLSL::FrameParams->ViewProjMat = HLSL::FrameParams->ProjMat * HLSL::BRDFParams->ViewMat;
    HLSL::FrameParams->InvViewProjMat = HLSL::BRDFParams->InvViewMat * HLSL::FrameParams->InvProjMat;

    // For the first frame, set the last frame's view-projection matrix
    // to the current frame's view-projection matrix
    if (HLSL::FrameParams->PrevViewProjMat == glm::identity<glm::mat4>())
        HLSL::FrameParams->PrevViewProjMat = HLSL::FrameParams->ViewProjMat;
}

void GITechDemo::OnDraw()
{
    RenderScheme::Draw();
}
