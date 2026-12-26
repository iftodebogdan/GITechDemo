#pragma once

// Brings the framework's render pass and render resource classes into the application's namespace

#include <SynesthesiaCore/render/RenderPass.h>
#include <SynesthesiaCore/render/RenderResource.h>
#include <SynesthesiaCore/render/ArtistParameter.h>
#include <SynesthesiaCore/app/Time.h>
#include <SynesthesiaCore/utils/ThreadSafeList.h>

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
    using SynesthesiaCore::ThreadSafeList;
}
