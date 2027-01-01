#include "stdafx.h"

#include <Synesthesia3D/Renderer.h>
#include <Synesthesia3D/RenderState.h>
#include <Synesthesia3D/ResourceManager.h>
#include <Synesthesia3D/Texture.h>
#include <Synesthesia3D/RenderTarget.h>
#include <Synesthesia3D/Profiler.h>
using namespace Synesthesia3D;

#include <SynesthesiaFramework/app/AppWindow.h>
using namespace SynesthesiaFramework;

#include "HDRToneMappingPass.h"
using namespace GITechDemoApp;

#include "AppResources.h"

HDRToneMappingPass::HDRToneMappingPass(const char* const passName, RenderPass* const parentPass)
    : RenderPass(passName, parentPass)
{}

HDRToneMappingPass::~HDRToneMappingPass()
{}

void HDRToneMappingPass::Update(const float fDeltaTime)
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    ResourceManager* ResourceMgr = RenderContext->GetResourceManager();
    if (!ResourceMgr)
        return;

    AppWindow* const pWindow = AppWindow::GetInstance();

    ResourceMgr->GetTexture(AverageLuminanceBuffer[0]->GetRenderTarget()->GetColorBuffer(0))->SetFilter(SF_MIN_MAG_POINT_MIP_NONE);
    ResourceMgr->GetTexture(AverageLuminanceBuffer[1]->GetRenderTarget()->GetColorBuffer(0))->SetFilter(SF_MIN_MAG_POINT_MIP_NONE);
    ResourceMgr->GetTexture(AverageLuminanceBuffer[2]->GetRenderTarget()->GetColorBuffer(0))->SetFilter(SF_MIN_MAG_POINT_MIP_NONE);
    ResourceMgr->GetTexture(AverageLuminanceBuffer[3]->GetRenderTarget()->GetColorBuffer(0))->SetFilter(SF_MIN_MAG_POINT_MIP_NONE);

    ResourceMgr->GetTexture(AdaptedLuminance[0]->GetRenderTarget()->GetColorBuffer(0))->SetFilter(SF_MIN_MAG_POINT_MIP_NONE);
    ResourceMgr->GetTexture(AdaptedLuminance[1]->GetRenderTarget()->GetColorBuffer(0))->SetFilter(SF_MIN_MAG_POINT_MIP_NONE);

    ResourceMgr->GetTexture(LDRToneMappedImageBuffer.GetRenderTarget()->GetColorBuffer(0))->SetFilter(SF_MIN_MAG_LINEAR_MIP_NONE);
    ResourceMgr->GetTexture(LDRToneMappedImageBuffer.GetRenderTarget()->GetColorBuffer(0))->SetSRGBEnabled(true);

    ColorCorrectionTexture.GetTexture()->SetFilter(SF_MIN_MAG_LINEAR_MIP_NONE);
    ColorCorrectionTexture.GetTexture()->SetAddressingMode(SAM_CLAMP);
    ColorCorrectionTexture.GetTexture()->SetSRGBEnabled(RenderConfig::PostProcessing::ColorCorrection::sRGBColorCorrectionTexture);

    std::swap(AdaptedLuminance[0], AdaptedLuminance[1]);

    HLSL::HDRToneMappingParams->FrameTime = std::clamp(Time::GetRealDeltaTime(), 0.f, 1.f / RenderConfig::PostProcessing::ToneMapping::AutoExposureSpeed);

    HLSL::LumaAdapt_LumaTarget = AverageLuminanceBuffer[3]->GetRenderTarget()->GetColorBuffer(0);
    HLSL::HDRToneMapping_ColorCorrectionTexture = ColorCorrectionTexture.GetHandle();

    HLSL::LumaCaptureParams->AvgLumaClamp = RenderConfig::PostProcessing::ToneMapping::AvgLumaClamp;

    HLSL::HDRToneMappingParams->ExposureBias = RenderConfig::PostProcessing::ToneMapping::ExposureBias;
    HLSL::HDRToneMappingParams->ShoulderStrength = RenderConfig::PostProcessing::ToneMapping::ShoulderStrength;
    HLSL::HDRToneMappingParams->LinearStrength = RenderConfig::PostProcessing::ToneMapping::LinearStrength;
    HLSL::HDRToneMappingParams->LinearAngle = RenderConfig::PostProcessing::ToneMapping::LinearAngle;
    HLSL::HDRToneMappingParams->ToeStrength = RenderConfig::PostProcessing::ToneMapping::ToeStrength;
    HLSL::HDRToneMappingParams->ToeNumerator = RenderConfig::PostProcessing::ToneMapping::ToeNumerator;
    HLSL::HDRToneMappingParams->ToeDenominator = RenderConfig::PostProcessing::ToneMapping::ToeDenominator;
    HLSL::HDRToneMappingParams->LinearWhite = RenderConfig::PostProcessing::ToneMapping::LinearWhite;

    HLSL::HDRToneMappingParams->ApplyColorCorrection = RenderConfig::PostProcessing::ColorCorrection::ApplyColorCorrection;
    HLSL::HDRToneMappingParams->sRGBColorCorrectionTexture = RenderConfig::PostProcessing::ColorCorrection::sRGBColorCorrectionTexture;
    HLSL::HDRToneMappingParams->ColorCorrectionTextureSize = (float)ColorCorrectionTexture.GetTexture()->GetWidth();

    HLSL::HDRToneMappingParams->FilmGrainAmount = RenderConfig::PostProcessing::FilmGrain::FilmGrainAmount;
}

// Measure average luminance level of scene
void HDRToneMappingPass::LuminanceMeasurementPass()
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    PUSH_PROFILE_MARKER("Luminance measurement");

    for (unsigned int i = 0; i < 4; i++)
    {
        switch (i)
        {
        case 0:
            PUSH_PROFILE_MARKER("64x64");
            break;
        case 1:
            PUSH_PROFILE_MARKER("16x16");
            break;
        case 2:
            PUSH_PROFILE_MARKER("4x4");
            break;
        case 3:
            PUSH_PROFILE_MARKER("1x1");
        }

        AverageLuminanceBuffer[i]->Enable();

        // Not necesarry
        //RenderContext->Clear(glm::vec4(0.f, 0.f, 0.f, 0.f), 1.f, 0);

        if (i == 0)
        {
            HLSL::LumaCaptureParams->TexSize = glm::vec4(
                (float)HDRDownsampleBuffer[SIXTEENTH]->GetRenderTarget()->GetWidth(),
                (float)HDRDownsampleBuffer[SIXTEENTH]->GetRenderTarget()->GetHeight(),
                1.f / (float)HDRDownsampleBuffer[SIXTEENTH]->GetRenderTarget()->GetWidth(),
                1.f / (float)HDRDownsampleBuffer[SIXTEENTH]->GetRenderTarget()->GetHeight()
            );
            HLSL::LumaCapture_LumaInput = HDRDownsampleBuffer[SIXTEENTH]->GetRenderTarget()->GetColorBuffer(0);
            HLSL::LumaCaptureParams->InitialLumaPass = true;
            HLSL::LumaCaptureParams->FinalLumaPass = false;
        }
        else
        {
            HLSL::LumaCaptureParams->TexSize = glm::vec4(
                (float)AverageLuminanceBuffer[i - 1]->GetRenderTarget()->GetWidth(),
                (float)AverageLuminanceBuffer[i - 1]->GetRenderTarget()->GetHeight(),
                1.f / (float)AverageLuminanceBuffer[i - 1]->GetRenderTarget()->GetWidth(),
                1.f / (float)AverageLuminanceBuffer[i - 1]->GetRenderTarget()->GetHeight()
            );
            HLSL::LumaCapture_LumaInput = AverageLuminanceBuffer[i - 1]->GetRenderTarget()->GetColorBuffer(0);
            HLSL::LumaCaptureParams->InitialLumaPass = false;

            if (i == 3)
                HLSL::LumaCaptureParams->FinalLumaPass = true;
            else
                HLSL::LumaCaptureParams->FinalLumaPass = false;
        }

        LumaCaptureShader.Enable();
        RenderContext->DrawVertexBuffer(FullScreenTri);
        LumaCaptureShader.Disable();

        AverageLuminanceBuffer[i]->Disable();

        POP_PROFILE_MARKER();
    }

    POP_PROFILE_MARKER();
}

void HDRToneMappingPass::LuminanceAdaptationPass()
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    PUSH_PROFILE_MARKER("Luminance adaptation");

    AdaptedLuminance[0]->Enable();

    // The depth of field pass uses the same shader for autofocus
    HLSL::LumaAdaptParams->LumaAdaptSpeed = RenderConfig::PostProcessing::ToneMapping::AutoExposureSpeed;
    HLSL::LumaAdaptParams->FrameTime = Time::GetRealDeltaTime();
    HLSL::LumaAdapt_LumaInput = AdaptedLuminance[1]->GetRenderTarget()->GetColorBuffer(0);

    LumaAdaptShader.Enable();
    RenderContext->DrawVertexBuffer(FullScreenTri);
    LumaAdaptShader.Disable();

    AdaptedLuminance[0]->Disable();

    POP_PROFILE_MARKER();
}

void HDRToneMappingPass::ToneMappingPass()
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    PUSH_PROFILE_MARKER("Tone mapping");

    LDRToneMappedImageBuffer.Enable();

    const bool sRGBEnabled = RenderContext->GetRenderStateManager()->GetSRGBWriteEnabled();
    RenderContext->GetRenderStateManager()->SetSRGBWriteEnabled(true);

    // Not necesarry
    //RenderContext->Clear(glm::vec4(0.f, 0.f, 0.f, 0.f), 1.f, 0);

    HLSL::HDRToneMapping_SourceTexture = LightAccumulationBuffer.GetRenderTarget()->GetColorBuffer(0);
    HLSL::HDRToneMapping_AvgLumaTexture = AdaptedLuminance[0]->GetRenderTarget()->GetColorBuffer(0);

    HDRToneMappingShader.Enable();
    RenderContext->DrawVertexBuffer(FullScreenTri);
    HDRToneMappingShader.Disable();

    RenderContext->GetRenderStateManager()->SetSRGBWriteEnabled(sRGBEnabled);

    LDRToneMappedImageBuffer.Disable();

    POP_PROFILE_MARKER();
}

void HDRToneMappingPass::Draw()
{
    if (!RenderConfig::PostProcessing::ToneMapping::Enabled)
        return;

    LuminanceMeasurementPass();
    LuminanceAdaptationPass();
    ToneMappingPass();
}

void HDRToneMappingPass::AllocateResources()
{
    // The first frame reads the previous one's value
    for (auto* const target : AdaptedLuminance)
        if (target->WaitUntilInitialized())
            target->GetRenderTarget()->SetInitialColor(glm::vec4(0.f, 0.f, 0.f, 0.f));
}

void HDRToneMappingPass::ReleaseResources()
{

}
