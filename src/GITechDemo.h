#ifndef GITECHDEMO_H_
#define GITECHDEMO_H_

#include <SynesthesiaCore/app/App.h>
#include <SynesthesiaCore/modules/ImGuiModule.h>
#include <SynesthesiaCore/modules/ProfilerModule.h>
using namespace SynesthesiaCore;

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
#endif
