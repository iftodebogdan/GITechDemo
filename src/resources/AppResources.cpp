#include "stdafx.h"

#include <Synesthesia3D/utils/Hash.h>

#include "GITechDemo.h"
#include "AppResources.h"
#include "FrameworkTypes.h"
#include "PBRMaterial.h"
#include "PBRMaterialTestPass.h"

#include "LensFlarePass.h"
#include "HDRToneMappingPass.h"
#include "FXAAPass.h"

using namespace GITechDemoApp;
using namespace Synesthesia3D;

// The macros for creating render resources
#include <SynesthesiaFramework/render/ResourceDefinitions.h>

#define CREATE_PBR_MATERIAL(Name, FolderPath) PBRMaterial Name(FolderPath)

///////////////////////////////////////////////////////////

namespace GITechDemoApp
{
    //////////////////////////////////////////
    // Start adding render resources here   //
    //////////////////////////////////////////

    ////////////////////////////////////////////////////////////////////////////
    // Various configurable parameters not used directly in shaders.          //
    // Most values are set by artist parameters below.                        //
    // Some correspond to the same shader parameter but have different        //
    // values depending on what render pass the shader is used in.            //
    // e.g. HLSL::DownsampleParams->BrightnessThreshold has different values  //
    // between the usages of DownsampleShader in BloomPass and LensFlarePass. //
    ////////////////////////////////////////////////////////////////////////////

    bool RenderConfig::Camera::Animation;
    int RenderConfig::Camera::AnimationTimeout;

    BoundingBox RenderConfig::Scene::WorldSpaceAABB;
    BoundingBox RenderConfig::Scene::LightSpaceAABB;

    bool RenderConfig::GBuffer::ZPrepass;
    int RenderConfig::GBuffer::DiffuseAnisotropy;
    bool RenderConfig::GBuffer::UseNormalMaps;
    bool RenderConfig::GBuffer::DrawAlphaTestGeometry;
    int RenderConfig::GBuffer::DebugViewColor;
    bool RenderConfig::GBuffer::DebugViewDepth;

    bool RenderConfig::DirectionalLight::Animation;
    bool RenderConfig::DirectionalLight::Enabled;
    int RenderConfig::DirectionalLight::BRDFModel;
    float RenderConfig::DirectionalLight::DiffuseFactor;
    float RenderConfig::DirectionalLight::SpecFactor;
    float RenderConfig::DirectionalLight::AmbientFactor;
    float RenderConfig::DirectionalLight::IrradianceFactor;
    float RenderConfig::DirectionalLight::ReflectionFactor;
    glm::vec3 RenderConfig::DirectionalLight::LightDir(0.f, -1.f, 0.f);

    bool RenderConfig::CascadedShadowMaps::DebugCascades;
    float RenderConfig::CascadedShadowMaps::CascadeBlendSize;
    bool RenderConfig::CascadedShadowMaps::DebugCameraView;
    float RenderConfig::CascadedShadowMaps::SplitFactor;
    float RenderConfig::CascadedShadowMaps::MaxViewDepth;
    const glm::ivec2 RenderConfig::CascadedShadowMaps::ShadowMapSize = glm::ivec2(4096, 4096);
    float RenderConfig::CascadedShadowMaps::DepthBias[HLSL::CSM::CascadeCount];
    float RenderConfig::CascadedShadowMaps::SlopeScaledDepthBias[HLSL::CSM::CascadeCount];

    bool RenderConfig::ReflectiveShadowMap::DebugCameraView;
    bool RenderConfig::ReflectiveShadowMap::Enabled;
    float RenderConfig::ReflectiveShadowMap::Intensity;
    float RenderConfig::ReflectiveShadowMap::KernelScale;
    float RenderConfig::ReflectiveShadowMap::WeightThreshold;
    bool RenderConfig::ReflectiveShadowMap::DebugUpscalePass;
    bool RenderConfig::ReflectiveShadowMap::QuarterResolution;
    bool RenderConfig::ReflectiveShadowMap::BilateralBlur;

    bool RenderConfig::DirectionalLightVolume::Enabled;
    float RenderConfig::DirectionalLightVolume::SampleCount;
    float RenderConfig::DirectionalLightVolume::SampleDistrib;
    float RenderConfig::DirectionalLightVolume::LightIntensity;
    float RenderConfig::DirectionalLightVolume::MultScatterIntensity;
    bool RenderConfig::DirectionalLightVolume::QuarterResolution;
    bool RenderConfig::DirectionalLightVolume::BlurSamples;
    bool RenderConfig::DirectionalLightVolume::DepthAwareBlur;
    float RenderConfig::DirectionalLightVolume::BlurDepthFalloff;
    bool RenderConfig::DirectionalLightVolume::DepthAwareUpscale;
    glm::vec4 RenderConfig::DirectionalLightVolume::LightColor;
    float RenderConfig::DirectionalLightVolume::FogVerticalFalloff;
    glm::vec3 RenderConfig::DirectionalLightVolume::FogSpeed;
    float RenderConfig::DirectionalLightVolume::UpsampleDepthThreshold;

    float RenderConfig::SkyBox::SunRadius;
    float RenderConfig::SkyBox::SunBrightness;

    bool RenderConfig::PostProcessing::Enabled;

    bool RenderConfig::PostProcessing::ScreenSpaceReflections::Enabled;
    float RenderConfig::PostProcessing::ScreenSpaceReflections::ReflectionIntensity;
    float RenderConfig::PostProcessing::ScreenSpaceReflections::Thickness;
    float RenderConfig::PostProcessing::ScreenSpaceReflections::SampleStride;
    bool RenderConfig::PostProcessing::ScreenSpaceReflections::ManualMaxSteps;
    float RenderConfig::PostProcessing::ScreenSpaceReflections::MaxSteps;
    float RenderConfig::PostProcessing::ScreenSpaceReflections::MaxRayDist;
    bool RenderConfig::PostProcessing::ScreenSpaceReflections::UseDither;

    bool RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::Enabled;
    float RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::SampleRadius;
    float RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::Intensity;
    float RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::Scale;
    float RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::Bias;
    bool RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::QuarterResolution;
    const unsigned int RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::BlurKernel[] = { 0, 1, 2 };

    bool RenderConfig::PostProcessing::DepthOfField::Enabled;
    float RenderConfig::PostProcessing::DepthOfField::FocalDepth;
    float RenderConfig::PostProcessing::DepthOfField::FocalLength;
    float RenderConfig::PostProcessing::DepthOfField::FStop;
    float RenderConfig::PostProcessing::DepthOfField::CoC;
    float RenderConfig::PostProcessing::DepthOfField::AutofocusTime;
    int RenderConfig::PostProcessing::DepthOfField::PassCount;
    float RenderConfig::PostProcessing::DepthOfField::HighlightThreshold;
    float RenderConfig::PostProcessing::DepthOfField::HighlightGain;
    bool RenderConfig::PostProcessing::DepthOfField::AnamorphicBokeh;
    bool RenderConfig::PostProcessing::DepthOfField::Autofocus;
    float RenderConfig::PostProcessing::DepthOfField::ApertureSize;

    bool RenderConfig::PostProcessing::Vignetting::Enabled;
    float RenderConfig::PostProcessing::Vignetting::VignOut;
    float RenderConfig::PostProcessing::Vignetting::VignIn;
    float RenderConfig::PostProcessing::Vignetting::VignFade;

    float RenderConfig::PostProcessing::ChromaticAberration::ChromaShiftAmount;

    float RenderConfig::PostProcessing::LensDistortion::QuarticDistortionCoef;
    float RenderConfig::PostProcessing::LensDistortion::CubicDistortionModifier;
    float RenderConfig::PostProcessing::LensDistortion::DistortionScale;

    bool RenderConfig::PostProcessing::MotionBlur::Enabled;
    float RenderConfig::PostProcessing::MotionBlur::Intensity;
    float RenderConfig::PostProcessing::MotionBlur::NumSamples;

    bool RenderConfig::PostProcessing::Bloom::Enabled;
    const unsigned int RenderConfig::PostProcessing::Bloom::BlurKernel[] = { 0, 1, 2, 3, 4, 4, 5, 6, 7 };
    float RenderConfig::PostProcessing::Bloom::BrightnessThreshold;
    float RenderConfig::PostProcessing::Bloom::Power;
    float RenderConfig::PostProcessing::Bloom::Strength;

    bool RenderConfig::PostProcessing::LensFlare::Enabled;
    bool RenderConfig::PostProcessing::LensFlare::Anamorphic;
    float RenderConfig::PostProcessing::LensFlare::AnamorphicIntensity;
    float RenderConfig::PostProcessing::LensFlare::BrightnessThreshold;
    float RenderConfig::PostProcessing::LensFlare::GhostSamples;
    float RenderConfig::PostProcessing::LensFlare::GhostDispersal;
    float RenderConfig::PostProcessing::LensFlare::GhostRadialWeightExp;
    float RenderConfig::PostProcessing::LensFlare::HaloSize;
    float RenderConfig::PostProcessing::LensFlare::HaloRadialWeightExp;
    bool RenderConfig::PostProcessing::LensFlare::ChromaShift;
    float RenderConfig::PostProcessing::LensFlare::ShiftFactor;
    float RenderConfig::PostProcessing::LensFlare::DirtIntensity;
    float RenderConfig::PostProcessing::LensFlare::StarBurstIntensity;
    const unsigned int RenderConfig::PostProcessing::LensFlare::BlurKernel[] = { 0, 1, 2 };

    bool RenderConfig::PostProcessing::ToneMapping::Enabled;
    float RenderConfig::PostProcessing::ToneMapping::ExposureBias;
    glm::vec2 RenderConfig::PostProcessing::ToneMapping::AvgLumaClamp;
    float RenderConfig::PostProcessing::ToneMapping::ShoulderStrength;
    float RenderConfig::PostProcessing::ToneMapping::LinearStrength;
    float RenderConfig::PostProcessing::ToneMapping::LinearAngle;
    float RenderConfig::PostProcessing::ToneMapping::ToeStrength;
    float RenderConfig::PostProcessing::ToneMapping::ToeNumerator;
    float RenderConfig::PostProcessing::ToneMapping::ToeDenominator;
    float RenderConfig::PostProcessing::ToneMapping::LinearWhite;
    float RenderConfig::PostProcessing::ToneMapping::AutoExposureSpeed;

    bool RenderConfig::PostProcessing::ColorCorrection::ApplyColorCorrection;
    bool RenderConfig::PostProcessing::ColorCorrection::sRGBColorCorrectionTexture;

    float RenderConfig::PostProcessing::FilmGrain::FilmGrainAmount;

    bool RenderConfig::PostProcessing::FastApproximateAntiAliasing::Enabled;
    float RenderConfig::PostProcessing::FastApproximateAntiAliasing::Subpix;
    float RenderConfig::PostProcessing::FastApproximateAntiAliasing::EdgeThreshold;
    float RenderConfig::PostProcessing::FastApproximateAntiAliasing::EdgeThresholdMin;
    bool RenderConfig::PostProcessing::FastApproximateAntiAliasing::UseEdgeDetection;
    float RenderConfig::PostProcessing::FastApproximateAntiAliasing::EdgeDepthThreshold;
    bool RenderConfig::PostProcessing::FastApproximateAntiAliasing::DebugEdgeDetection;

    bool RenderConfig::PostProcessing::ASCIIEffect::Enabled;
    int RenderConfig::PostProcessing::ASCIIEffect::ResolutionDescaler;
    float RenderConfig::PostProcessing::ASCIIEffect::Gamma;
    bool RenderConfig::PostProcessing::ASCIIEffect::UseColor;
    //------------------------------------------------------



    /////////////////////
    // Misc. resources //
    /////////////////////
    
    VertexBuffer*   FullScreenTri = nullptr;

    //------------------------------------------------------



    //////////////
    // Models   //
    //////////////

    SYN_DEFINE_MODEL(SponzaScene,    "models/sponza/sponza.s3dmdl");
    SYN_DEFINE_MODEL(SphereModel,    "models/pbr-test/sphere.s3dmdl");

    //------------------------------------------------------



    //////////////
    // Shaders  //
    //////////////

    SYN_DEFINE_SHADER(DirectionalLightVolumeShader,      "shaders/DirectionalLightVolume.hlsl");
    SYN_DEFINE_SHADER(RSMUpscaleShader,                  "shaders/RSMUpscale.hlsl");
    SYN_DEFINE_SHADER(RSMApplyShader,                    "shaders/RSMApply.hlsl");
    SYN_DEFINE_SHADER(ScreenSpaceReflectionShader,       "shaders/ScreenSpaceReflection.hlsl");
    SYN_DEFINE_SHADER(DirectionalLightShader,            "shaders/DirectionalLight.hlsl");
    SYN_DEFINE_SHADER(SphericalLensFlareFeaturesShader,  "shaders/SphericalLensFlareFeatures.hlsl");
    SYN_DEFINE_SHADER(SsaoShader,                        "shaders/SSAO.hlsl");
    SYN_DEFINE_SHADER(BilateralBlurShader,               "shaders/BilateralBlur.hlsl");
    SYN_DEFINE_SHADER(BokehDofShader,                    "shaders/BokehDoF.hlsl");
    SYN_DEFINE_SHADER(FxaaShader,                        "shaders/FXAA.hlsl");
    SYN_DEFINE_SHADER(AnamorphicLensFlareBlurShader,     "shaders/AnamorphicLensFlareBlur.hlsl");
    SYN_DEFINE_SHADER(AnamorphicLensFlareFeaturesShader, "shaders/AnamorphicLensFlareFeatures.hlsl");
    SYN_DEFINE_SHADER(BloomShader,                       "shaders/Bloom.hlsl");
    SYN_DEFINE_SHADER(DownsampleShader,                  "shaders/Downsample.hlsl");
    SYN_DEFINE_SHADER(LumaCaptureShader,                 "shaders/LumaCapture.hlsl");
    SYN_DEFINE_SHADER(NearestDepthUpscaleShader,         "shaders/NearestDepthUpscale.hlsl");
    SYN_DEFINE_SHADER(MotionBlurShader,                  "shaders/MotionBlur.hlsl");
    SYN_DEFINE_SHADER(GBufferGenerationShader,           "shaders/GBufferGeneration.hlsl");
    SYN_DEFINE_SHADER(HDRToneMappingShader,              "shaders/HDRToneMapping.hlsl");
    SYN_DEFINE_SHADER(LumaAdaptShader,                   "shaders/LumaAdapt.hlsl");
    SYN_DEFINE_SHADER(ColorCopyShader,                   "shaders/ColorCopy.hlsl");
    SYN_DEFINE_SHADER(RSMCaptureShader,                  "shaders/RSMCapture.hlsl");
    SYN_DEFINE_SHADER(DepthPassShader,                   "shaders/DepthPass.hlsl");
    SYN_DEFINE_SHADER(DepthPassAlphaTestShader,          "shaders/DepthPassAlphaTest.hlsl");
    SYN_DEFINE_SHADER(SkyBoxShader,                      "shaders/Skybox.hlsl");
    SYN_DEFINE_SHADER(LensFlareApplyShader,              "shaders/LensFlareApply.hlsl");
    SYN_DEFINE_SHADER(DepthCopyShader,                   "shaders/DepthCopy.hlsl");
    SYN_DEFINE_SHADER(ASCIIEffect,                       "shaders/ASCIIEffect.hlsl");

    //------------------------------------------------------



    ///////////////////
    // PBR Materials //
    ///////////////////

    CREATE_PBR_MATERIAL(BambooWood,                     "bamboo_wood");
    CREATE_PBR_MATERIAL(CrateredRock,                   "cratered_rock");
    CREATE_PBR_MATERIAL(DirtySlightlyPittedConcrete,    "dirty_slightly_pitted_concrete");
    CREATE_PBR_MATERIAL(DryBrownDirt,                   "dry_brown_dirt");
    CREATE_PBR_MATERIAL(GreasyWornMetal,                "greasy_worn_metal");
    CREATE_PBR_MATERIAL(OctogonStoneCobble,             "octogon_stone_cobble");
    CREATE_PBR_MATERIAL(PaintPeelingConcrete,           "paint_peeling_concrete");
    CREATE_PBR_MATERIAL(PolishedGranite,                "polished_granite");
    CREATE_PBR_MATERIAL(PolishedSpeckledMarble,         "polished_speckled_marble");
    CREATE_PBR_MATERIAL(RockInfusedWithCopper,          "rock_infused_with_copper");
    CREATE_PBR_MATERIAL(RustedStreakedIron,             "rusted_streaked_iron");
    CREATE_PBR_MATERIAL(RustedIron,                     "rusted_iron");
    CREATE_PBR_MATERIAL(ScuffedAluminum,                "scuffed_aluminum");
    CREATE_PBR_MATERIAL(ScuffedCopper,                  "scuffed_copper");
    CREATE_PBR_MATERIAL(ScuffedGold,                    "scuffed_gold");
    CREATE_PBR_MATERIAL(ScuffedIron,                    "scuffed_iron");
    CREATE_PBR_MATERIAL(ScuffedTitanium,                "scuffed_titanium");
    CREATE_PBR_MATERIAL(WornOutOldBrickWall,            "worn_out_old_brick_wall");
    CREATE_PBR_MATERIAL(WornPaintedCement,              "worn_painted_cement");
    CREATE_PBR_MATERIAL(WornScuffedPlastic,             "worn_scuffed_plastic");

    //------------------------------------------------------



    //////////////
    // Textures //
    //////////////

    SYN_DEFINE_TEXTURE(SkyTexture,               "textures/sky.s3dtex");
    SYN_DEFINE_TEXTURE(IrradianceTexture,        "textures/irradiance.s3dtex");
    SYN_DEFINE_TEXTURE(EnvironmentTexture,       "textures/envmap.s3dtex");
    SYN_DEFINE_TEXTURE(LensFlareGhostColorLUT,   "textures/LensFlareGhostColorLUT.s3dtex");
    SYN_DEFINE_TEXTURE(LensFlareDirtTexture,     "textures/LensFlareDirt.s3dtex");
    SYN_DEFINE_TEXTURE(LensFlareStarBurstTexture,"textures/LensFlareStarBurst.s3dtex");
    SYN_DEFINE_TEXTURE(BayerMatrix,              "textures/bayer_matrix.s3dtex");
    SYN_DEFINE_TEXTURE(NoiseTexture,             "textures/noise.s3dtex");
    SYN_DEFINE_TEXTURE(ColorCorrectionTexture,   "textures/ContrastEnhance.s3dtex");
    SYN_DEFINE_TEXTURE(ASCIIMap,                 "textures/ascii_map.s3dtex");

    //------------------------------------------------------



    //////////////////////
    // Render targets   //
    //////////////////////

    // Geometry buffer (G-Buffer)
    //  RT0:    A8R8G8B8 with diffuse albedo in RGB and specular power in A
    //  RT1:    G16R16F with compressed normals (stereographic projection)
    //  RT2:    G16R16 with material type (dielectric/metallic) in R and roughness in G (Cook-Torrance only)
    //  RT3:    G16R16F with vertex normals, which are innately low frequency, required to reduce noise from indirect lighting
    //  DS:     INTZ (for sampling as a regular texture later)
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(GBuffer, PF_A8R8G8B8, PF_G16R16F, PF_G16R16, PF_G16R16F, 1.f, 1.f, PF_INTZ);

    // Utility depth buffers: hyperbolic and camera space, full and quarter resolution depth buffers
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(HyperbolicQuarterDepthBuffer, PF_R32F, 0.5f, 0.5f, PF_NONE);
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(LinearFullDepthBuffer, PF_R32F, 1.f, 1.f, PF_NONE);
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(LinearQuarterDepthBuffer, PF_R32F, 0.5f, 0.5f, PF_NONE);

    // Shadow map for the directional light (the dummy color buffer is required because of D3D9 limitations
    SYN_DEFINE_STATIC_RENDER_TARGET(ShadowMapDir, PF_NONE, RenderConfig::CascadedShadowMaps::ShadowMapSize[0], RenderConfig::CascadedShadowMaps::ShadowMapSize[1], PF_INTZ);

    // Render target in which we accumulate the light contribution from all light sources (also known as the scene color buffer)
    // It contains a regular depth-stencil surface in which we will copy-resolve our INTZ depth texture from the G-Buffer
    // (the depth is required for correctly rendering the sky, among other things)
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(LightAccumulationBuffer, PF_A16B16G16R16F, 1.f, 1.f, PF_D24S8);

    // Reflective Shadow Map render target
    SYN_DEFINE_STATIC_RENDER_TARGET(RSMBuffer, PF_A8R8G8B8, PF_G16R16F, RenderConfig::ReflectiveShadowMap::RSMSize, RenderConfig::ReflectiveShadowMap::RSMSize, PF_INTZ);

    // Indirect lighting accumulation buffer (quarter resolution)
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(IndirectLightAccumulationBuffer0, PF_A16B16G16R16F, 0.5f, 0.5f, PF_NONE);
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(IndirectLightAccumulationBuffer1, PF_A16B16G16R16F, 0.5f, 0.5f, PF_NONE);

    // Volumetric light accumulation buffer
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(VolumetricLightFullBuffer0, PF_R16F, 1.f, 1.f, PF_NONE);
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(VolumetricLightFullBuffer1, PF_R16F, 1.f, 1.f, PF_NONE);
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(VolumetricLightQuarterBuffer0, PF_R16F, 0.5f, 0.5f, PF_NONE);
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(VolumetricLightQuarterBuffer1, PF_R16F, 0.5f, 0.5f, PF_NONE);

    // HDR downsampled buffer (1/4 and 1/16 resolution)
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(HDRDownsampleQuarterBuffer, PF_A16B16G16R16F, 0.5f, 0.5f, PF_NONE);
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(HDRDownsampleSixteenthBuffer, PF_A16B16G16R16F, 0.25f, 0.25f, PF_NONE);

    // HDR downsampled buffer for bloom pass (1/16 resolution, no volumetric lighting)
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(HDRDownsampleForBloomBuffer, PF_A16B16G16R16F, 0.25f, 0.25f, PF_NONE);

    // Average luminance buffers (64x64, 16x16, 4x4, two 1x1, one target luma, one current luma)
    SYN_DEFINE_STATIC_RENDER_TARGET(AverageLuminanceBuffer0, PF_R16F, 64u, 64u, PF_NONE);
    SYN_DEFINE_STATIC_RENDER_TARGET(AverageLuminanceBuffer1, PF_R16F, 16u, 16u, PF_NONE);
    SYN_DEFINE_STATIC_RENDER_TARGET(AverageLuminanceBuffer2, PF_R16F, 4u, 4u, PF_NONE);
    SYN_DEFINE_STATIC_RENDER_TARGET(AverageLuminanceBuffer3, PF_R16F, 1u, 1u, PF_NONE);

    // Adapted luminance for simulating light adaptation effect
    SYN_DEFINE_STATIC_RENDER_TARGET(AdaptedLuminance0, PF_R16F, 1u, 1u, PF_NONE);
    SYN_DEFINE_STATIC_RENDER_TARGET(AdaptedLuminance1, PF_R16F, 1u, 1u, PF_NONE);

    // HDR bloom render targets
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(BloomBuffer0, PF_A16B16G16R16F, 0.25f, 0.25f, PF_NONE);
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(BloomBuffer1, PF_A16B16G16R16F, 0.25f, 0.25f, PF_NONE);

    // LDR tone mapped render target
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(LDRToneMappedImageBuffer, PF_A8R8G8B8, 1.f, 1.f, PF_NONE);

    // LDR FXAA render target
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(LDRFxaaImageBuffer, PF_A8R8G8B8, 1.f, 1.f, PF_NONE);

    // Ambient occlusion render targets
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(SSAOFullBuffer0, PF_L8, 1.f, 1.f, PF_NONE);
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(SSAOFullBuffer1, PF_L8, 1.f, 1.f, PF_NONE);
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(SSAOQuarterBuffer0, PF_L8, 0.5f, 0.5f, PF_NONE);
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(SSAOQuarterBuffer1, PF_L8, 0.5f, 0.5f, PF_NONE);

    // Depth of field render targets
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(DepthOfFieldBuffer0, PF_A16B16G16R16F, 1.f, 1.f, PF_NONE);
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(DepthOfFieldBuffer1, PF_A16B16G16R16F, 1.f, 1.f, PF_NONE);
    SYN_DEFINE_STATIC_RENDER_TARGET(AutofocusBuffer0, PF_R16F, 1u, 1u, PF_NONE);
    SYN_DEFINE_STATIC_RENDER_TARGET(AutofocusBuffer1, PF_R16F, 1u, 1u, PF_NONE);

    // Motion blur render target
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(MotionBlurBuffer, PF_A16B16G16R16F, 1.f, 1.f, PF_NONE);

    // Lens flare render targets
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(SphericalLensFlareBuffer0, PF_A16B16G16R16F, 0.5f, 0.5f, PF_NONE);
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(SphericalLensFlareBuffer1, PF_A16B16G16R16F, 0.5f, 0.5f, PF_NONE);
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(AnamorphicLensFlareBuffer0, PF_A16B16G16R16F, 0.03125f, 0.5f, PF_NONE);
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(AnamorphicLensFlareBuffer1, PF_A16B16G16R16F, 0.03125f, 0.5f, PF_NONE);
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(AnamorphicLensFlareBuffer2, PF_A16B16G16R16F, 0.25f, 0.25f, PF_NONE);

    // ASCII render effect render target
    SYN_DEFINE_DYNAMIC_RENDER_TARGET(ASCIIEffectBuffer, PF_A8R8G8B8, 1.f, 1.f, PF_NONE);

    // Arrays of render targets for easier handling
    RenderTarget* VolumetricLightFullBuffer[2] = {
        &VolumetricLightFullBuffer0,
        &VolumetricLightFullBuffer1
    };

    RenderTarget* VolumetricLightQuarterBuffer[2] = {
        &VolumetricLightQuarterBuffer0,
        &VolumetricLightQuarterBuffer1
    };

    RenderTarget* HDRDownsampleBuffer[2] = {
        &HDRDownsampleQuarterBuffer,
        &HDRDownsampleSixteenthBuffer
    };

    RenderTarget* AverageLuminanceBuffer[4] = {
        &AverageLuminanceBuffer0,
        &AverageLuminanceBuffer1,
        &AverageLuminanceBuffer2,
        &AverageLuminanceBuffer3
    };

    RenderTarget* BloomBuffer[2] = {
        &BloomBuffer0,
        &BloomBuffer1
    };

    RenderTarget* SSAOFullBuffer[2] = {
        &SSAOFullBuffer0,
        &SSAOFullBuffer1
    };

    RenderTarget* SSAOQuarterBuffer[2] = {
        &SSAOQuarterBuffer0,
        &SSAOQuarterBuffer1
    };

    RenderTarget* DepthOfFieldBuffer[2] = {
        &DepthOfFieldBuffer0,
        &DepthOfFieldBuffer1
    };

    RenderTarget* AdaptedLuminance[2] = {
        &AdaptedLuminance0,
        &AdaptedLuminance1
    };

    RenderTarget* AutofocusBuffer[2] = {
        &AutofocusBuffer0,
        &AutofocusBuffer1
    };

    RenderTarget* SphericalLensFlareBuffer[2] = {
        &SphericalLensFlareBuffer0,
        &SphericalLensFlareBuffer1
    };

    RenderTarget* AnamorphicLensFlareBuffer[3] = {
        &AnamorphicLensFlareBuffer0,
        &AnamorphicLensFlareBuffer1,
        &AnamorphicLensFlareBuffer2
    };

    RenderTarget* IndirectLightAccumulationBuffer[2] = {
        &IndirectLightAccumulationBuffer0,
        &IndirectLightAccumulationBuffer1
    };

    //------------------------------------------------------



    //////////////////////////////////////////
    // Start adding artist parameters here  //
    //////////////////////////////////////////

    // Window properties -----------------------------------
    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Fullscreen enabled",
        "Toggle between window mode and fulscreen mode",
        "Window",
        RenderConfig::Window::Fullscreen,
        false);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Borderless windowed mode",
        "Toggle between regular windowed and borderless windowed mode",
        "Window",
        RenderConfig::Window::Borderless,
        true);

    SYN_DEFINE_ARTIST_DROPDOWN(
        "Resolution",
        "Set the resolution (only affects fullscreen mode)",
        "Window",
        GITechDemo::GetSupportedResolutionList,
        RenderConfig::Window::ResolutionIdx);

    SYN_DEFINE_ARTIST_DROPDOWN(
        "Refresh rate",
        "Set the refresh rate of the display (only affects fullscreen mode)",
        "Window",
        GITechDemo::GetSupportedRefreshRateList,
        RenderConfig::Window::RefreshRateIdx);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "VSync enabled",
        "Synchronizes backbuffer swapping with screen refresh rate",
        "Window",
        RenderConfig::Window::VSync,
        false);
    //------------------------------------------------------

    // Camera ----------------------------------------------
    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Infinite projection",
        "Use a projection matrix with an infinite far plane",
        "Camera",
        RenderConfig::Camera::InfiniteProjection,
        true);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Z-Near",
        "Distance to the nearest Z clip plane",
        "Camera",
        RenderConfig::Camera::ZNear,
        0.1f,
        10.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Z-Far",
        "Distance to the furthest Z clip plane (if not infinite projection)",
        "Camera",
        RenderConfig::Camera::ZFar,
        10.f,
        5000.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "FOV",
        "Vertical field of view",
        "Camera",
        RenderConfig::Camera::FoV,
        1.f,
        60.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Movement speed",
        "Camera movement speed",
        "Camera",
        RenderConfig::Camera::MoveSpeed,
        1.f,
        250.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Speed up factor",
        "Camera speed multiplier when pressing the 'speed up' button",
        "Camera",
        RenderConfig::Camera::SpeedUpFactor,
        1.f,
        5.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Slow down factor",
        "Camera speed multiplier when pressing the 'slow down' button",
        "Camera",
        RenderConfig::Camera::SlowDownFactor,
        0.1f,
        0.1f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Rotation speed",
        "Camera rotation speed",
        "Camera",
        RenderConfig::Camera::RotationSpeed,
        1.f,
        75.f);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Camera animation",
        "Camera animation toggle (no collisions with world geometry)",
        "Camera",
        RenderConfig::Camera::Animation,
        true);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Animation timeout",
        "Seconds it takes until the camera animation kicks in",
        "Camera",
        RenderConfig::Camera::AnimationTimeout,
        1,
        30);
    //------------------------------------------------------

    // G-Buffer --------------------------------------------
    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Z-prepass",
        "Populate the scene's depth buffer before generating the G-Buffer",
        "G-Buffer",
        RenderConfig::GBuffer::ZPrepass,
        true);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Draw alpha test geometry",
        "Draw geometry that uses alpha testing when Z-prepass is active.",
        "G-Buffer",
        RenderConfig::GBuffer::DrawAlphaTestGeometry,
        true);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Diffuse anisotropic level",
        "Anisotropic filtering level for diffuse textures",
        "G-Buffer",
        RenderConfig::GBuffer::DiffuseAnisotropy,
        1,
        MAX_ANISOTROPY);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Use normal maps",
        "Toggles the use of normal maps or vertex normals",
        "G-Buffer",
        RenderConfig::GBuffer::UseNormalMaps,
        true);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Debug view G-Buffer",
        "0 - albedo; 1 - normals; 2 - material/roughness; 3 - vertex normals",
        "G-Buffer",
        RenderConfig::GBuffer::DebugViewColor,
        1,
        -1);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Debug view depth buffer",
        "View the depth buffer (linear, scaled by far plane distance)",
        "G-Buffer",
        RenderConfig::GBuffer::DebugViewDepth,
        false);
    //------------------------------------------------------

    // Directional light -----------------------------------
    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Directional lights enable",
        "Toggle the rendering of directional lights",
        "Directional light",
        RenderConfig::DirectionalLight::Enabled,
        true);

    SYN_DEFINE_ARTIST_PARAMETER(
        "BRDF model",
        "0 - Blinn-Phong; 1 - Cook-Torrance GGX; 2 - Cook-Torrance Beckmann; 3 - Ashikhmin-Shirley; 4 - Ward",
        "Directional light",
        RenderConfig::DirectionalLight::BRDFModel,
        1,
        HLSL::BRDF::CookTorranceGGX);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Diffuse factor",
        "Scale value for diffuse light equation",
        "Directional light",
        RenderConfig::DirectionalLight::DiffuseFactor,
        0.1f,
        20.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Specular factor",
        "Scale value for specular light equation (Blinn-Phong only)",
        "Directional light",
        RenderConfig::DirectionalLight::SpecFactor,
        0.1f,
        25.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Ambient factor",
        "Scale value for ambient light equation",
        "Directional light",
        RenderConfig::DirectionalLight::AmbientFactor,
        0.1f,
        0.25f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Irradiance factor",
        "Scale value for irradiance map (Cook-Torrance only)",
        "Directional light",
        RenderConfig::DirectionalLight::IrradianceFactor,
        0.1f,
        1.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Reflection factor",
        "Scale value for reflection map (Cook-Torrance only)",
        "Directional light",
        RenderConfig::DirectionalLight::ReflectionFactor,
        0.1f,
        1.f);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Light animation",
        "Directional light animation toggle",
        "Directional light",
        RenderConfig::DirectionalLight::Animation,
        true);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Light direction - X axis",
        "Directional light direction on the X axis of the world",
        "Directional light",
        RenderConfig::DirectionalLight::LightDir[0],
        0.01f,
        0.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Light direction - Z axis",
        "Directional light direction on the Z axis of the world",
        "Directional light",
        RenderConfig::DirectionalLight::LightDir[2],
        0.01f,
        0.f);
    //------------------------------------------------------

    // CSM -------------------------------------------------
    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Debug cascades",
        "Draw cascades with different colors",
        "Cascaded shadow map",
        RenderConfig::CascadedShadowMaps::DebugCascades,
        false);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Cascade blend size",
        "The size of the blend band between overlapping cascades",
        "Cascaded shadow map",
        RenderConfig::CascadedShadowMaps::CascadeBlendSize,
        1.f,
        50.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "CSM distribution",
        "Factor affecting the distribution of shadow map cascades",
        "Cascaded shadow map",
        RenderConfig::CascadedShadowMaps::SplitFactor,
        0.1f,
        0.7f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "CSM range",
        "Shadow draw distance",
        "Cascaded shadow map",
        RenderConfig::CascadedShadowMaps::MaxViewDepth,
        10.f,
        3000.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Depth bias 1",
        "Depth bias for cascade 1",
        "Cascaded shadow map",
        RenderConfig::CascadedShadowMaps::DepthBias[0],
        0.0001f,
        0.002f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Slope scaled depth bias 1",
        "Slope scaled depth bias for cascade 1",
        "Cascaded shadow map",
        RenderConfig::CascadedShadowMaps::SlopeScaledDepthBias[0],
        0.1f,
        2.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Depth bias 2",
        "Depth bias for cascade 2",
        "Cascaded shadow map",
        RenderConfig::CascadedShadowMaps::DepthBias[1],
        0.0001f,
        0.002f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Slope scaled depth bias 2",
        "Slope scaled depth bias for cascade 2",
        "Cascaded shadow map",
        RenderConfig::CascadedShadowMaps::SlopeScaledDepthBias[1],
        0.1f,
        2.5f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Depth bias 3",
        "Depth bias for cascade 3",
        "Cascaded shadow map",
        RenderConfig::CascadedShadowMaps::DepthBias[2],
        0.0001f,
        0.0015f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Slope scaled depth bias 3",
        "Slope scaled depth bias for cascade 3",
        "Cascaded shadow map",
        RenderConfig::CascadedShadowMaps::SlopeScaledDepthBias[2],
        0.1f,
        2.5f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Depth bias 4",
        "Depth bias for cascade 4",
        "Cascaded shadow map",
        RenderConfig::CascadedShadowMaps::DepthBias[3],
        0.0001f,
        0.001f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Slope scaled depth bias 4",
        "Slope scaled depth bias for cascade 4",
        "Cascaded shadow map",
        RenderConfig::CascadedShadowMaps::SlopeScaledDepthBias[3],
        0.1f,
        1.5f);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Debug CSM camera",
        "Draw the cascaded shadow map on-screen",
        "Cascaded shadow map",
        RenderConfig::CascadedShadowMaps::DebugCameraView,
        false);
    //------------------------------------------------------
    
    // Screen space reflections ----------------------------
    SYN_DEFINE_ARTIST_BOOLPARAM(
        "SSR enable",
        "Toggle the rendering of screen space reflections",
        "Screen space reflections",
        RenderConfig::PostProcessing::ScreenSpaceReflections::Enabled,
        true);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Reflection intensity",
        "Scale value for the intensity of reflections",
        "Screen space reflections",
        RenderConfig::PostProcessing::ScreenSpaceReflections::ReflectionIntensity,
        0.1f,
        2.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Object thickness",
        "Used to determine if ray hits are valid",
        "Screen space reflections",
        RenderConfig::PostProcessing::ScreenSpaceReflections::Thickness,
        1.f,
        100.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Sample stride",
        "Number of pixels to jump between each ray march iteration",
        "Screen space reflections",
        RenderConfig::PostProcessing::ScreenSpaceReflections::SampleStride,
        10.f,
        25.f);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Manual maximum steps",
        "Manually adjust maximum number of steps, or calculate it dynamically",
        "Screen space reflections",
        RenderConfig::PostProcessing::ScreenSpaceReflections::ManualMaxSteps,
        false);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Maximum step count",
        "Maximum number of ray march iterations before returning a miss",
        "Screen space reflections",
        RenderConfig::PostProcessing::ScreenSpaceReflections::MaxSteps,
        10.f,
        200.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Maximum ray distance",
        "Maximum distance to ray march before returning a miss",
        "Screen space reflections",
        RenderConfig::PostProcessing::ScreenSpaceReflections::MaxRayDist,
        100.f,
        3000.f);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Use dithering",
        "Use a bayer matrix to offset the starting positions of rays",
        "Screen space reflections",
        RenderConfig::PostProcessing::ScreenSpaceReflections::UseDither,
        true);
    //------------------------------------------------------

    // SSAO ------------------------------------------------
    SYN_DEFINE_ARTIST_BOOLPARAM(
        "SSAO enable",
        "Toggle the rendering of screen space ambient occlusion",
        "SSAO",
        RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::Enabled,
        true);

    SYN_DEFINE_ARTIST_PARAMETER(
        "SSAO sample radius",
        "Radius in which occluders are searched for",
        "SSAO",
        RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::SampleRadius,
        1.f,
        10.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "SSAO intensity",
        "Intensity of SSAO effect",
        "SSAO",
        RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::Intensity,
        1.f,
        5.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "SSAO scale",
        "Scale for the occlusion attenuation with distance",
        "SSAO",
        RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::Scale,
        0.01f,
        0.05f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "SSAO bias",
        "Bias for the occlusion attenuation with normal differences",
        "SSAO",
        RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::Bias,
        0.01f,
        0.25f);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Quarter resolution SSAO",
        "Toggle rendering into a quarter resolution buffer",
        "SSAO",
        RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::QuarterResolution,
        true);
    //------------------------------------------------------

    // RSM -------------------------------------------------
    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Indirect lights enable",
        "Toggle the rendering of indirect lights",
        "Reflective shadow map",
        RenderConfig::ReflectiveShadowMap::Enabled,
        true);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Intensity",
        "The intensity of the indirect light",
        "Reflective shadow map",
        RenderConfig::ReflectiveShadowMap::Intensity,
        100.f,
        12500.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Kernel scale",
        "Scale value for the kernel size for sampling the RSM",
        "Reflective shadow map",
        RenderConfig::ReflectiveShadowMap::KernelScale,
        0.001f,
        0.025f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Upscale threshold",
        "Affects the number of rejected pixels during upscaling",
        "Reflective shadow map",
        RenderConfig::ReflectiveShadowMap::WeightThreshold,
        0.001f,
        0.002f);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Debug upscale pass",
        "Draws rejected pixels with a red color",
        "Reflective shadow map",
        RenderConfig::ReflectiveShadowMap::DebugUpscalePass,
        false);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Quarter resolution RSM",
        "Toggle rendering into a quarter resolution buffer",
        "Reflective shadow map",
        RenderConfig::ReflectiveShadowMap::QuarterResolution,
        true);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Bilateral blur RSM",
        "Toggle blurring of the RSM accumulation buffer",
        "Reflective shadow map",
        RenderConfig::ReflectiveShadowMap::BilateralBlur,
        true);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Debug RSM camera",
        "Draw the reflective shadow map on-screen",
        "Reflective shadow map",
        RenderConfig::ReflectiveShadowMap::DebugCameraView,
        false);
    //------------------------------------------------------

    // Sky -------------------------------------------------
    SYN_DEFINE_ARTIST_PARAMETER(
        "Sun radius",
        "Affects the radius of the sun",
        "Sky",
        RenderConfig::SkyBox::SunRadius,
        10.f,
        15000.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Sun brightness",
        "Affects the brightness of the sun",
        "Sky",
        RenderConfig::SkyBox::SunBrightness,
        10.f,
        500.f);
    //------------------------------------------------------

    // Volumetric lights -----------------------------------
    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Volumetric lights enable",
        "Toggle the rendering of the volumetric lighting effect (directional)",
        "Volumetric lights",
        RenderConfig::DirectionalLightVolume::Enabled,
        true);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Accumulation sample count",
        "The number of samples taken across the ray's length",
        "Volumetric lights",
        RenderConfig::DirectionalLightVolume::SampleCount,
        10.f,
        32);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Accumulation sample distribution",
        "< 1 means higher density of samples near the camera",
        "Volumetric lights",
        RenderConfig::DirectionalLightVolume::SampleDistrib,
        0.1f,
        0.5f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Accumulation intensity",
        "Intensity of the volumetric effect",
        "Volumetric lights",
        RenderConfig::DirectionalLightVolume::LightIntensity,
        0.1f,
        1.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Mult. scatter intensity",
        "Intensity of the faked multiple scattering effect",
        "Volumetric lights",
        RenderConfig::DirectionalLightVolume::MultScatterIntensity,
        0.01f,
        0.1f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Fog color - red",
        "Red color channel value for fog",
        "Volumetric lights",
        RenderConfig::DirectionalLightVolume::LightColor[0],
        0.01f,
        1.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Fog color - green",
        "Green color channel value for fog",
        "Volumetric lights",
        RenderConfig::DirectionalLightVolume::LightColor[1],
        0.01f,
        0.9f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Fog color - blue",
        "Blue color channel value for fog",
        "Volumetric lights",
        RenderConfig::DirectionalLightVolume::LightColor[2],
        0.01f,
        0.75f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Fog vertical falloff",
        "Factor for the exponential vertical falloff of the fog effect",
        "Volumetric lights",
        RenderConfig::DirectionalLightVolume::FogVerticalFalloff,
        1.f,
        15.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Fog speed X axis",
        "Speed of fog effect on the X axis (world space units / sec)",
        "Volumetric lights",
        RenderConfig::DirectionalLightVolume::FogSpeed[0],
        1.f,
        100.f);

    SYN_DEFINE_ARTIST_PARAMETER("Fog speed Y axis",
        "Speed of fog effect on the Y axis (world space units / sec)",
        "Volumetric lights",
        RenderConfig::DirectionalLightVolume::FogSpeed[1],
        1.f,
        -60.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Fog speed Z axis",
        "Speed of fog effect on the Z axis (world space units / sec)",
        "Volumetric lights",
        RenderConfig::DirectionalLightVolume::FogSpeed[2],
        1.f,
        100.f);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Blur samples",
        "Toggle the use of an additional blur pass",
        "Volumetric lights",
        RenderConfig::DirectionalLightVolume::BlurSamples,
        true);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Depth-aware blur",
        "Make the blur pass depth-aware so as not to cause light bleeding",
        "Volumetric lights",
        RenderConfig::DirectionalLightVolume::DepthAwareBlur,
        true);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Blur depth falloff",
        "A scaling factor for the blur weights around edges",
        "Volumetric lights",
        RenderConfig::DirectionalLightVolume::BlurDepthFalloff,
        0.0001f,
        0.0025f);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Depth-aware upscaling",
        "Make the upscale pass depth-aware so as not to cause artifacts",
        "Volumetric lights",
        RenderConfig::DirectionalLightVolume::DepthAwareUpscale,
        true);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Upsample depth threshold",
        "A threshold for edge detection used to reduce upscaling artifacts",
        "Volumetric lights",
        RenderConfig::DirectionalLightVolume::UpsampleDepthThreshold,
        0.0001f,
        0.0015f);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Quarter resolution accumulation",
        "Toggle the use of an intermediary quarter resolution target",
        "Volumetric lights",
        RenderConfig::DirectionalLightVolume::QuarterResolution,
        true);
    //------------------------------------------------------

    // Post-processing -------------------------------------
    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Post-processing enable",
        "Toggle post-processing effects",
        "Post-processing effects",
        RenderConfig::PostProcessing::Enabled,
        true);
    //------------------------------------------------------

    // Bokeh DoF -------------------------------------------
    SYN_DEFINE_ARTIST_BOOLPARAM(
        "DoF enable",
        "Toggle the rendering of the depth of field effect",
        "Depth of field",
        RenderConfig::PostProcessing::DepthOfField::Enabled,
        true);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Focal depth",
        "Focal distance value in meters (overridden by autofocus)",
        "Depth of field",
        RenderConfig::PostProcessing::DepthOfField::FocalDepth,
        1.f,
        100.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Focal length",
        "Focal length in mm",
        "Depth of field",
        RenderConfig::PostProcessing::DepthOfField::FocalLength,
        1.f,
        100.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "F-stop",
        "F-stop value",
        "Depth of field",
        RenderConfig::PostProcessing::DepthOfField::FStop,
        0.1f,
        2.8f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Circle of confusion",
        "Circle of confusion size in mm (35mm film = 0.03mm)",
        "Depth of field",
        RenderConfig::PostProcessing::DepthOfField::CoC,
        0.1f,
        0.03f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Aperture size",
        "Affects size of bokeh",
        "Depth of field",
        RenderConfig::PostProcessing::DepthOfField::ApertureSize,
        0.001f,
        0.0075f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "DoF pass count",
        "The number of times to apply the DoF shader",
        "Depth of field",
        RenderConfig::PostProcessing::DepthOfField::PassCount,
        1,
        4);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Highlight threshold",
        "Brightness-pass filter threshold (higher = sparser bokeh)",
        "Depth of field",
        RenderConfig::PostProcessing::DepthOfField::HighlightThreshold,
        0.1f,
        3.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Highlight gain",
        "Brightness gain (higher = more prominent bokeh)",
        "Depth of field",
        RenderConfig::PostProcessing::DepthOfField::HighlightGain,
        0.1f,
        1.f);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Anamorphic bokeh",
        "Stretch bokeh effect like on an anamorphic lens",
        "Depth of field",
        RenderConfig::PostProcessing::DepthOfField::AnamorphicBokeh,
        false);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Autofocus",
        "Use autofocus",
        "Depth of field",
        RenderConfig::PostProcessing::DepthOfField::Autofocus,
        true);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Autofocus time",
        "Autofocus animation duration in seconds",
        "Depth of field",
        RenderConfig::PostProcessing::DepthOfField::AutofocusTime,
        0.1f,
        0.25f);
    //------------------------------------------------------

    // Vignetting (part of DoF shader) ---------------------
    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Vignetting",
        "Optical lens vignetting effect",
        "Vignetting",
        RenderConfig::PostProcessing::Vignetting::Enabled,
        true);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Vignetting out",
        "Vignetting outer border",
        "Vignetting",
        RenderConfig::PostProcessing::Vignetting::VignOut,
        0.1f,
        1.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Vignetting in",
        "Vignetting inner border",
        "Vignetting",
        RenderConfig::PostProcessing::Vignetting::VignIn,
        0.1f,
        0.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Vignetting fade",
        "F-stops until vignette fades",
        "Vignetting",
        RenderConfig::PostProcessing::Vignetting::VignFade,
        1.f,
        22.f);
    //------------------------------------------------------

    // Chromatic aberration (part of DoF shader) -----------
    SYN_DEFINE_ARTIST_PARAMETER(
        "Chroma shift amount",
        "The amount of chromatic separation",
        "Chromatic aberration",
        RenderConfig::PostProcessing::ChromaticAberration::ChromaShiftAmount,
        0.1f,
        3.f);
    //------------------------------------------------------

    // Lens distortion (part of DoF shader) ----------------
    SYN_DEFINE_ARTIST_PARAMETER(
        "K coefficient",
        "Quartic distortion coefficient",
        "Lens distortion",
        RenderConfig::PostProcessing::LensDistortion::QuarticDistortionCoef,
        0.1f,
        0.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "K cube modifier",
        "Cubic distortion modifier",
        "Lens distortion",
        RenderConfig::PostProcessing::LensDistortion::CubicDistortionModifier,
        0.1f,
        0.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Distortion scale",
        "Scales the screen to compensate for overscan/underscan",
        "Lens distortion",
        RenderConfig::PostProcessing::LensDistortion::DistortionScale,
        0.01f,
        1.f);
    //------------------------------------------------------

    // Motion blur -----------------------------------------
    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Motion blur enable",
        "Toggle the rendering of the motion blur effect",
        "Motion blur",
        RenderConfig::PostProcessing::MotionBlur::Enabled,
        true);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Motion blur intensity",
        "The intensity of the motion blur effect",
        "Motion blur",
        RenderConfig::PostProcessing::MotionBlur::Intensity,
        0.01f,
        0.01f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Motion blur sample count",
        "The number of samples along the velocity vector",
        "Motion blur",
        RenderConfig::PostProcessing::MotionBlur::NumSamples,
        1,
        5);
    //------------------------------------------------------

    // Bloom -----------------------------------------------
    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Bloom enable",
        "Toggle the rendering of the bloom effect",
        "Bloom",
        RenderConfig::PostProcessing::Bloom::Enabled,
        true);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Bloom brightness threshold",
        "Threshold for the low-pass brightness filter",
        "Bloom",
        RenderConfig::PostProcessing::Bloom::BrightnessThreshold,
        0.1f,
        0.6f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Bloom power",
        "Exponent of bloom intensity value",
        "Bloom",
        RenderConfig::PostProcessing::Bloom::Power,
        0.1f,
        1.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Bloom strength",
        "Strength of bloom intensity value",
        "Bloom",
        RenderConfig::PostProcessing::Bloom::Strength,
        0.1f,
        0.75f);
    //------------------------------------------------------

    // Lens flare ------------------------------------------
    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Lens flare enable",
        "Toggle the rendering of the lens flare effect",
        "Lens flare",
        RenderConfig::PostProcessing::LensFlare::Enabled,
        true);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Anamorphic lens flare",
        "Choose between anamorphic and spherical lens flare",
        "Lens flare",
        RenderConfig::PostProcessing::LensFlare::Anamorphic,
        true);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Anamorphic intensity",
        "Adjust the intensity of the anamophic lens flares",
        "Lens flare",
        RenderConfig::PostProcessing::LensFlare::AnamorphicIntensity,
        1.f,
        10.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Brigthness threshold",
        "Brightness threshold for lens flare feature generation",
        "Lens flare",
        RenderConfig::PostProcessing::LensFlare::BrightnessThreshold,
        0.1f,
        3.5f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Ghost sample count",
        "Number of samples for \"ghost\" features",
        "Lens flare",
        RenderConfig::PostProcessing::LensFlare::GhostSamples,
        1.f,
        5.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Ghost dispersion factor",
        "Dispersion factor (distance) for \"ghost\" features",
        "Lens flare",
        RenderConfig::PostProcessing::LensFlare::GhostDispersal,
        0.1f,
        0.37f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Ghost radial weight",
        "Falloff factor for bright spots that are near screen edges",
        "Lens flare",
        RenderConfig::PostProcessing::LensFlare::GhostRadialWeightExp,
        0.1f,
        1.5f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Halo size",
        "Halo size scale factor",
        "Lens flare",
        RenderConfig::PostProcessing::LensFlare::HaloSize,
        0.1f,
        0.6f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Halo radial weight",
        "Determines halo thickness",
        "Lens flare",
        RenderConfig::PostProcessing::LensFlare::HaloRadialWeightExp,
        0.1f,
        5.f);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Chroma shift enable",
        "Toggle the application of a chromatic aberration effect",
        "Lens flare",
        RenderConfig::PostProcessing::LensFlare::ChromaShift,
        true);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Chroma shift factor",
        "Intensity of chromatic aberration effect",
        "Lens flare",
        RenderConfig::PostProcessing::LensFlare::ShiftFactor,
        0.1f,
        1.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Lens dirt intensity",
        "Scale factor for lens dirt texture samples",
        "Lens flare",
        RenderConfig::PostProcessing::LensFlare::DirtIntensity,
        0.1f,
        0.3f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Lens star burst intensity",
        "Scale factor for lens star burst texture samples",
        "Lens flare",
        RenderConfig::PostProcessing::LensFlare::StarBurstIntensity,
        0.1f,
        0.5f);
    //------------------------------------------------------

    // Tone mapping ----------------------------------------
    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Tone mapping enable",
        "Toggle tone mapping",
        "HDR tone mapping",
        RenderConfig::PostProcessing::ToneMapping::Enabled,
        true);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Exposure bias",
        "Scales color intensities before tone mapping",
        "HDR tone mapping",
        RenderConfig::PostProcessing::ToneMapping::ExposureBias,
        0.1f,
        0.3f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Lower luma bound",
        "Minimum average luma clamp used for exposure adjustment",
        "HDR tone mapping",
        RenderConfig::PostProcessing::ToneMapping::AvgLumaClamp[0],
        0.01f,
        0.00001f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Upper luma bound",
        "Maximum average luma clamp used for exposure adjustment",
        "HDR tone mapping",
        RenderConfig::PostProcessing::ToneMapping::AvgLumaClamp[1],
        0.01f,
        0.25f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Shoulder strength",
        "Strength of the shoulder part of the filmic tone mapping curve",
        "HDR tone mapping",
        RenderConfig::PostProcessing::ToneMapping::ShoulderStrength,
        0.1f,
        0.15f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Linear strength",
        "Strength of the linear part of the filmic tone mapping curve",
        "HDR tone mapping",
        RenderConfig::PostProcessing::ToneMapping::LinearStrength,
        0.1f,
        0.5f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Linear angle",
        "Angle of the linear part of the filmic tone mapping curve",
        "HDR tone mapping",
        RenderConfig::PostProcessing::ToneMapping::LinearAngle,
        0.1f,
        0.07f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Toe strength",
        "Strength of the toe part of the filmic tone mapping curve",
        "HDR tone mapping",
        RenderConfig::PostProcessing::ToneMapping::ToeStrength,
        0.1f,
        3.f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Toe numerator",
        "Numerator of the toe part of the filmic tone mapping curve",
        "HDR tone mapping",
        RenderConfig::PostProcessing::ToneMapping::ToeNumerator,
        0.01f,
        0.02f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Toe denominator",
        "Denominator of the toe part of the filmic tone mapping curve",
        "HDR tone mapping",
        RenderConfig::PostProcessing::ToneMapping::ToeDenominator,
        0.1f,
        0.25f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Linear white",
        "Reference linear white value of the filmic tone mapping curve",
        "HDR tone mapping",
        RenderConfig::PostProcessing::ToneMapping::LinearWhite,
        0.1f,
        11.2f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Exposure adapt speed",
        "Seconds in which the exposure adapts to scene brightness",
        "HDR tone mapping",
        RenderConfig::PostProcessing::ToneMapping::AutoExposureSpeed,
        0.1f,
        1.f);
    //------------------------------------------------------

    // Color correction (part of HDR tonemapping shader) ---
    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Apply color correction",
        "Use the provided 3D color lookup table to do color correction",
        "Color correction",
        RenderConfig::PostProcessing::ColorCorrection::ApplyColorCorrection,
        true);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "sRGB color lookup table",
        "Enable if the 3D color lookup table is sRGB encoded, disable if it is linear",
        "Color correction",
        RenderConfig::PostProcessing::ColorCorrection::sRGBColorCorrectionTexture,
        true);
    //------------------------------------------------------

    // Film grain (part of HDR tonemapping shader) ---------
    SYN_DEFINE_ARTIST_PARAMETER(
        "Film grain amount",
        "Amount of film grain applied to the image",
        "Film grain",
        RenderConfig::PostProcessing::FilmGrain::FilmGrainAmount,
        0.0001f,
        0.003f);
    //------------------------------------------------------

    // FXAA ------------------------------------------------
    SYN_DEFINE_ARTIST_BOOLPARAM(
        "FXAA enable",
        "Toggle the FXAA filter",
        "FXAA",
        RenderConfig::PostProcessing::FastApproximateAntiAliasing::Enabled,
        true);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Antialiasing factor",
        "Amount of sub-pixel aliasing removal",
        "FXAA",
        RenderConfig::PostProcessing::FastApproximateAntiAliasing::Subpix,
        0.01f,
        0.75f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Edge threshold",
        "Minimum amount of local contrast to apply algorithm",
        "FXAA",
        RenderConfig::PostProcessing::FastApproximateAntiAliasing::EdgeThreshold,
        0.01f,
        0.166f);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Darkness threshold",
        "Keeps the algorithm from processing darks",
        "FXAA",
        RenderConfig::PostProcessing::FastApproximateAntiAliasing::EdgeThresholdMin,
        0.01f,
        0.0833f);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Apply FXAA only on edges",
        "Enables depth based edge detection for conditional FXAA application",
        "FXAA",
        RenderConfig::PostProcessing::FastApproximateAntiAliasing::UseEdgeDetection,
        false);

    SYN_DEFINE_ARTIST_PARAMETER(
        "Edge detection threshold",
        "Adjusts threshold of depth based edge detection algorithm",
        "FXAA",
        RenderConfig::PostProcessing::FastApproximateAntiAliasing::EdgeDepthThreshold,
        0.0001f,
        0.00025f);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "Debug FXAA edge detection",
        "Highlight pixels that have FXAA applied",
        "FXAA",
        RenderConfig::PostProcessing::FastApproximateAntiAliasing::DebugEdgeDetection,
        false);
    //------------------------------------------------------


    // ASCII Effect ----------------------------------------
    SYN_DEFINE_ARTIST_BOOLPARAM(
        "ASCII effect enable",
        "Toggle the ASCII effect filter",
        "ASCII Effect",
        RenderConfig::PostProcessing::ASCIIEffect::Enabled,
        false);

    SYN_DEFINE_ARTIST_PARAMETER(
        "ASCII effect resolution descaler",
        "Determines output resolution (source resolution / 2^ResolutionDescaler)",
        "ASCII Effect",
        RenderConfig::PostProcessing::ASCIIEffect::ResolutionDescaler,
        1,
        4);

    SYN_DEFINE_ARTIST_PARAMETER(
        "ASCII effect gamma",
        "Adjusts gamma for source image luminance. Used to offset banding.",
        "ASCII Effect",
        RenderConfig::PostProcessing::ASCIIEffect::Gamma,
        0.1f,
        0.3f);

    SYN_DEFINE_ARTIST_BOOLPARAM(
        "ASCII effect color",
        "Toggle the use of color for the ASCII effect filter",
        "ASCII Effect",
        RenderConfig::PostProcessing::ASCIIEffect::UseColor,
        true);
    //------------------------------------------------------
}
