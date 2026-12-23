#ifndef FRAMEWORK_TYPES_H_
#define FRAMEWORK_TYPES_H_

// Brings the framework's render pass and render resource classes into the application's namespace

#include <SynesthesiaCore/render/RenderPass.h>
#include <SynesthesiaCore/render/RenderResource.h>
#include <SynesthesiaCore/render/ArtistParameter.h>
#include <SynesthesiaCore/app/Time.h>

namespace GITechDemoApp
{
    using SynesthesiaCore::RenderPass;
    using SynesthesiaCore::RenderResource;
    using SynesthesiaCore::Model;
    using SynesthesiaCore::Texture;
    using SynesthesiaCore::Shader;
    using SynesthesiaCore::RenderTarget;
    using SynesthesiaCore::ShaderConstantTemplate;
    using SynesthesiaCore::ArtistParameter;
    using SynesthesiaCore::Time;
}

#endif // FRAMEWORK_TYPES_H_
