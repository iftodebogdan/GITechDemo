#pragma once

#include <SynesthesiaFramework/app/App.h>
#include <SynesthesiaFramework/modules/ImGuiModule.h>
#include <SynesthesiaFramework/modules/ProfilerModule.h>
using namespace SynesthesiaFramework;

#include "modules/GITDCameraModule.h"

namespace GITechDemoApp
{
    class GITechDemo : public App
    {
    public:
        GITechDemo();
        ~GITechDemo();

        ImGuiModule& GetImGui() { return m_tImGui; }
        ProfilerModule& GetProfiler() { return m_tProfiler; }

    protected:
        bool OnInit() override;
        void OnLoadResources() override;
        void OnUpdate(const float fDeltaTime) override;
        void OnDraw() override;
        void OnRelease() override;

    private:
        ImGuiModule      m_tImGui    { *this };
        ProfilerModule   m_tProfiler { *this, m_tImGui };
        GITDCameraModule m_tCamera   { *this, m_tImGui };
    };
}
