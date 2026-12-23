#ifndef GITD_CAMERA_MODULE_H_
#define GITD_CAMERA_MODULE_H_

#include <SynesthesiaCore/modules/FlyCameraModule.h>
#include <SynesthesiaCore/utils/PerlinNoise.h>

namespace SynesthesiaCore
{
    class ImGuiModule;
}

namespace GITechDemoApp
{
    // The demo's camera. It leaves the user's input to the UI while that has the focus,
    // and flies through the scene by itself after the user has been idle for a while.
    class GITDCameraModule : public SynesthesiaCore::FlyCameraModule
    {
    public:
        GITDCameraModule(SynesthesiaCore::App& app, const SynesthesiaCore::ImGuiModule& imgui);

    protected:
        bool Init() override;
        void Update(const float fDeltaTime) override;
        bool AcceptsInput() const override;

    private:
        void Animate(const float fDeltaTime);

        const SynesthesiaCore::ImGuiModule& m_rImGui;

        SynesthesiaCore::Perlin m_tNoise;
        float m_fIdleTime;
        float m_fAnimationTime;
    };
}

#endif // GITD_CAMERA_MODULE_H_
