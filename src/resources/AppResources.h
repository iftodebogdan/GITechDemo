#pragma once

#include <Synesthesia3D/Renderer.h>
#include <SynesthesiaFramework/app/App.h>
#include <SynesthesiaFramework/modules/FlyCameraModule.h>
#include "FrameworkTypes.h"

// The macros for declaring render resources, also used by the shaders to create their textures and constants
#include <SynesthesiaFramework/render/ResourceDeclarations.h>

#include "Shaders.h"

///////////////////////////////////////////////////////////

namespace GITechDemoApp
{
    using namespace Synesthesia3D;

    struct BoundingBox
    {
        // Nothing is inside yet
        glm::vec3 vMin = glm::vec3(FLT_MAX);
        glm::vec3 vMax = glm::vec3(-FLT_MAX);

        void Extend(const glm::vec3& point)
        {
            vMin = glm::min(vMin, point);
            vMax = glm::max(vMax, point);
        }
    };

    // Shaders
    SYN_DECLARE_SHADER(BokehDofShader);
    SYN_DECLARE_SHADER(RSMUpscaleShader);
    SYN_DECLARE_SHADER(RSMApplyShader);
    SYN_DECLARE_SHADER(DirectionalLightShader);
    SYN_DECLARE_SHADER(SkyBoxShader);
    SYN_DECLARE_SHADER(GBufferGenerationShader);
    SYN_DECLARE_SHADER(DepthPassShader);
    SYN_DECLARE_SHADER(DepthPassAlphaTestShader);
    SYN_DECLARE_SHADER(DepthCopyShader);
    SYN_DECLARE_SHADER(ColorCopyShader);
    SYN_DECLARE_SHADER(RSMCaptureShader);
    SYN_DECLARE_SHADER(DownsampleShader);
    SYN_DECLARE_SHADER(LumaCaptureShader);
    SYN_DECLARE_SHADER(LumaAdaptShader);
    SYN_DECLARE_SHADER(HDRToneMappingShader);
    SYN_DECLARE_SHADER(BloomShader);
    SYN_DECLARE_SHADER(FxaaShader);
    SYN_DECLARE_SHADER(SsaoShader);
    SYN_DECLARE_SHADER(MotionBlurShader);
    SYN_DECLARE_SHADER(SphericalLensFlareFeaturesShader);
    SYN_DECLARE_SHADER(LensFlareApplyShader);
    SYN_DECLARE_SHADER(DirectionalLightVolumeShader);
    SYN_DECLARE_SHADER(BilateralBlurShader);
    SYN_DECLARE_SHADER(NearestDepthUpscaleShader);
    SYN_DECLARE_SHADER(AnamorphicLensFlareFeaturesShader);
    SYN_DECLARE_SHADER(AnamorphicLensFlareBlurShader);
    SYN_DECLARE_SHADER(ScreenSpaceReflectionShader);
    SYN_DECLARE_SHADER(ASCIIEffect);
    //------------------------------------------------------

    // Models (manage their own textures, no need to declare them)
    SYN_DECLARE_MODEL(SponzaScene);
    SYN_DECLARE_MODEL(SphereModel);
    //------------------------------------------------------

    // Textures (not referenced by models, i.e. custom/utility textures, etc.)
    SYN_DECLARE_TEXTURE(SkyTexture);
    SYN_DECLARE_TEXTURE(IrradianceTexture);
    SYN_DECLARE_TEXTURE(EnvironmentTexture);
    SYN_DECLARE_TEXTURE(LensFlareGhostColorLUT);
    SYN_DECLARE_TEXTURE(LensFlareDirtTexture);
    SYN_DECLARE_TEXTURE(LensFlareStarBurstTexture);
    SYN_DECLARE_TEXTURE(BayerMatrix);
    SYN_DECLARE_TEXTURE(NoiseTexture);
    SYN_DECLARE_TEXTURE(ColorCorrectionTexture);
    SYN_DECLARE_TEXTURE(ASCIIMap);
    //------------------------------------------------------

    // Render targets
    SYN_DECLARE_RENDER_TARGET(GBuffer);
    SYN_DECLARE_RENDER_TARGET(HyperbolicQuarterDepthBuffer);
    SYN_DECLARE_RENDER_TARGET(LinearFullDepthBuffer);
    SYN_DECLARE_RENDER_TARGET(LinearQuarterDepthBuffer);
    SYN_DECLARE_RENDER_TARGET(ShadowMapDir);
    SYN_DECLARE_RENDER_TARGET(LightAccumulationBuffer);
    SYN_DECLARE_RENDER_TARGET(RSMBuffer);
    SYN_DECLARE_RENDER_TARGET(IndirectLightAccumulationBuffer0);
    SYN_DECLARE_RENDER_TARGET(IndirectLightAccumulationBuffer1);
    SYN_DECLARE_RENDER_TARGET(VolumetricLightFullBuffer0);
    SYN_DECLARE_RENDER_TARGET(VolumetricLightFullBuffer1);
    SYN_DECLARE_RENDER_TARGET(VolumetricLightQuarterBuffer0);
    SYN_DECLARE_RENDER_TARGET(VolumetricLightQuarterBuffer1);
    SYN_DECLARE_RENDER_TARGET(HDRDownsampleQuarterBuffer);
    SYN_DECLARE_RENDER_TARGET(HDRDownsampleSixteenthBuffer);
    SYN_DECLARE_RENDER_TARGET(HDRDownsampleForBloomBuffer);
    SYN_DECLARE_RENDER_TARGET(AverageLuminanceBuffer0);
    SYN_DECLARE_RENDER_TARGET(AverageLuminanceBuffer1);
    SYN_DECLARE_RENDER_TARGET(AverageLuminanceBuffer2);
    SYN_DECLARE_RENDER_TARGET(AverageLuminanceBuffer3);
    SYN_DECLARE_RENDER_TARGET(AdaptedLuminance0);
    SYN_DECLARE_RENDER_TARGET(AdaptedLuminance1);
    SYN_DECLARE_RENDER_TARGET(BloomBuffer0);
    SYN_DECLARE_RENDER_TARGET(BloomBuffer1);
    SYN_DECLARE_RENDER_TARGET(LDRToneMappedImageBuffer);
    SYN_DECLARE_RENDER_TARGET(LDRFxaaImageBuffer);
    SYN_DECLARE_RENDER_TARGET(SSAOFullBuffer0);
    SYN_DECLARE_RENDER_TARGET(SSAOFullBuffer1);
    SYN_DECLARE_RENDER_TARGET(SSAOQuarterBuffer0);
    SYN_DECLARE_RENDER_TARGET(SSAOQuarterBuffer1);
    SYN_DECLARE_RENDER_TARGET(DepthOfFieldBuffer0);
    SYN_DECLARE_RENDER_TARGET(DepthOfFieldBuffer1);
    SYN_DECLARE_RENDER_TARGET(AutofocusBuffer0);
    SYN_DECLARE_RENDER_TARGET(AutofocusBuffer1);
    SYN_DECLARE_RENDER_TARGET(MotionBlurBuffer);
    SYN_DECLARE_RENDER_TARGET(SphericalLensFlareBuffer0);
    SYN_DECLARE_RENDER_TARGET(SphericalLensFlareBuffer1);
    SYN_DECLARE_RENDER_TARGET(AnamorphicLensFlareBuffer0);
    SYN_DECLARE_RENDER_TARGET(AnamorphicLensFlareBuffer1);
    SYN_DECLARE_RENDER_TARGET(AnamorphicLensFlareBuffer2);
    SYN_DECLARE_RENDER_TARGET(ASCIIEffectBuffer);

    enum HDRDownsampleBufferIndex {
        QUARTER = 0,
        SIXTEENTH = 1
    };

    extern RenderTarget* VolumetricLightFullBuffer[2];
    extern RenderTarget* VolumetricLightQuarterBuffer[2];
    extern RenderTarget* HDRDownsampleBuffer[2];
    extern RenderTarget* AverageLuminanceBuffer[4];
    extern RenderTarget* BloomBuffer[2];
    extern RenderTarget* SSAOFullBuffer[2];
    extern RenderTarget* SSAOQuarterBuffer[2];
    extern RenderTarget* DepthOfFieldBuffer[2];
    extern RenderTarget* AdaptedLuminance[2];
    extern RenderTarget* AutofocusBuffer[2];
    extern RenderTarget* SphericalLensFlareBuffer[2];
    extern RenderTarget* AnamorphicLensFlareBuffer[3];
    extern RenderTarget* IndirectLightAccumulationBuffer[2];
    //------------------------------------------------------

    // Used for fullscreen effects, post-processing, etc.
    extern VertexBuffer*    FullScreenTri;
    //------------------------------------------------------

    // Various configurable parameters not used directly in shaders
    struct RenderConfig
    {
        typedef SynesthesiaFramework::WindowSettings Window;

        struct Camera : public SynesthesiaFramework::CameraSettings
        {
            static bool Animation;
            static int AnimationTimeout;
        };

        struct Scene
        {
            static BoundingBox WorldSpaceAABB;
            static BoundingBox LightSpaceAABB;
        };

        struct GBuffer
        {
            static bool ZPrepass;
            static int DiffuseAnisotropy;
            static bool UseNormalMaps;
            static bool DrawAlphaTestGeometry;
            static int DebugViewColor;
            static bool DebugViewDepth;
        };

        struct DirectionalLight
        {
            static bool Animation;
            static bool Enabled;
            static int BRDFModel;
            static float DiffuseFactor;
            static float SpecFactor;
            static float AmbientFactor;
            static float IrradianceFactor;
            static float ReflectionFactor;
            static glm::vec3 LightDir;
        };

        struct CascadedShadowMaps
        {
            static bool DebugCascades;
            static float CascadeBlendSize;
            static bool DebugCameraView;
            static float SplitFactor;
            static float MaxViewDepth;
            static const unsigned int PCFMaxSampleCount = 16;
            static const glm::ivec2 ShadowMapSize;
            static float DepthBias[];
            static float SlopeScaledDepthBias[];
        };

        struct ReflectiveShadowMap
        {
            static bool DebugCameraView;
            static bool Enabled;
            static float Intensity;
            static float KernelScale;
            static float WeightThreshold;
            static bool DebugUpscalePass;
            static bool QuarterResolution;
            static bool BilateralBlur;
            static const unsigned int RSMSize = 1024;
        };

        struct DirectionalLightVolume
        {
            static bool Enabled;
            static float SampleCount;
            static float SampleDistrib;
            static float LightIntensity;
            static float MultScatterIntensity;
            static bool QuarterResolution;
            static bool BlurSamples;
            static bool DepthAwareBlur;
            static float BlurDepthFalloff;
            static bool DepthAwareUpscale;
            static glm::vec4 LightColor;
            static float FogVerticalFalloff;
            static glm::vec3 FogSpeed;
            static float UpsampleDepthThreshold;
        };

        struct SkyBox
        {
            static float SunRadius;
            static float SunBrightness;
        };

        struct PostProcessing
        {
            static bool Enabled;

            struct ScreenSpaceReflections
            {
                static bool Enabled;
                static float ReflectionIntensity;
                static float Thickness;
                static float SampleStride;
                static bool ManualMaxSteps;
                static float MaxSteps;
                static float MaxRayDist;
                static bool UseDither;
            };

            struct ScreenSpaceAmbientOcclusion
            {
                static bool Enabled;
                static float SampleRadius;
                static float Intensity;
                static float Scale;
                static float Bias;
                static bool QuarterResolution;
                static const unsigned int BlurKernelCount = 3;
                static const unsigned int BlurKernel[BlurKernelCount];
            };

            struct DepthOfField
            {
                static bool Enabled;
                static float FocalDepth;
                static float FocalLength;
                static float FStop;
                static float CoC;
                static float AutofocusTime;
                static int PassCount;
                static float HighlightThreshold;
                static float HighlightGain;
                static bool AnamorphicBokeh;
                static bool Autofocus;
                static float ApertureSize;
            };

            struct Vignetting
            {
                static bool Enabled;
                static float VignOut;
                static float VignIn;
                static float VignFade;
            };

            struct ChromaticAberration
            {
                static float ChromaShiftAmount;
            };

            struct LensDistortion
            {
                static float QuarticDistortionCoef;
                static float CubicDistortionModifier;
                static float DistortionScale;
            };

            struct MotionBlur
            {
                static bool Enabled;
                static float Intensity;
                static float NumSamples;
            };

            struct Bloom
            {
                static bool Enabled;
                static const unsigned int BlurKernelCount = 9;
                static const unsigned int BlurKernel[BlurKernelCount];
                static float BrightnessThreshold;
                static float Power;
                static float Strength;
            };

            struct LensFlare
            {
                static bool Enabled;
                static bool Anamorphic;
                static float AnamorphicIntensity;
                static float BrightnessThreshold;
                static float GhostSamples;
                static float GhostDispersal;
                static float GhostRadialWeightExp;
                static float HaloSize;
                static float HaloRadialWeightExp;
                static bool ChromaShift;
                static float ShiftFactor;
                static float DirtIntensity;
                static float StarBurstIntensity;
                static const unsigned int BlurKernelCount = 3;
                static const unsigned int BlurKernel[BlurKernelCount];
                static const unsigned int AnamorphicBlurPassCount = 6;
            };

            struct ToneMapping
            {
                static bool Enabled;
                static float ExposureBias;
                static glm::vec2 AvgLumaClamp;
                static float ShoulderStrength;
                static float LinearStrength;
                static float LinearAngle;
                static float ToeStrength;
                static float ToeNumerator;
                static float ToeDenominator;
                static float LinearWhite;
                static float AutoExposureSpeed;
            };

            struct ColorCorrection
            {
                static bool ApplyColorCorrection;
                static bool sRGBColorCorrectionTexture;
            };

            struct FilmGrain
            {
                static float FilmGrainAmount;
            };

            struct FastApproximateAntiAliasing
            {
                static bool Enabled;
                static float Subpix;
                static float EdgeThreshold;
                static float EdgeThresholdMin;
                static bool UseEdgeDetection;
                static float EdgeDepthThreshold;
                static bool DebugEdgeDetection;
            };

            struct ASCIIEffect
            {
                static bool Enabled;
                static int ResolutionDescaler;
                static float Gamma;
                static bool UseColor;
            };
        };
    };
    //------------------------------------------------------
}
