#pragma once

// Brings the framework's render pass and render resource classes into the application's namespace

#include <SynesthesiaFramework/render/RenderPass.h>
#include <SynesthesiaFramework/render/RenderResource.h>
#include <SynesthesiaFramework/render/ArtistParameter.h>
#include <SynesthesiaFramework/app/Time.h>
#include <SynesthesiaFramework/utils/ThreadSafeList.h>

namespace GITechDemoApp
{
    using SynesthesiaFramework::RenderPass;
    using SynesthesiaFramework::RenderResource;
    using SynesthesiaFramework::Model;
    using SynesthesiaFramework::Texture;
    using SynesthesiaFramework::Shader;
    using SynesthesiaFramework::RenderTarget;
    using SynesthesiaFramework::ShaderConstantTemplate;
    using SynesthesiaFramework::ArtistParameter;
    using SynesthesiaFramework::Time;
    using SynesthesiaFramework::ThreadSafeList;
}
