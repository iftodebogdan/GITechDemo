#pragma once

#include <SynesthesiaFramework/modules/FlyCameraModule.h>
#include <SynesthesiaFramework/utils/PerlinNoise.h>

namespace SynesthesiaFramework
{
    class ImGuiModule;
}

namespace GITechDemoApp
{
    // GITechDemo's camera. It leaves the user's input to the UI while that has the focus,
    // and flies through the scene by itself after the user has been idle for a while.
    class GITDCameraModule : public SynesthesiaFramework::FlyCameraModule
    {
    public:
        GITDCameraModule(SynesthesiaFramework::App& app, const SynesthesiaFramework::ImGuiModule& imgui);

    protected:
        bool Init() override;
        void Update(const float fDeltaTime) override;
        bool AcceptsInput() const override;

    private:
        void Animate(const float fDeltaTime);

        const SynesthesiaFramework::ImGuiModule& m_rImGui;

        SynesthesiaFramework::Perlin m_tNoise;
        float m_fIdleTime;
        float m_fAnimationTime;
    };
}
