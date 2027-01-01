#include "stdafx.h"

#include <SynesthesiaFramework/modules/ImGuiModule.h>
using namespace SynesthesiaFramework;

#include "modules/GITDCameraModule.h"
#include "AppResources.h"
using namespace GITechDemoApp;

GITDCameraModule::GITDCameraModule(App& app, const ImGuiModule& imgui)
    : FlyCameraModule(app)
    , m_rImGui(imgui)
    , m_tNoise(1, 0.05f, 1.f, *(int*)("GITD") /*(int)time(NULL)*/)
    , m_fIdleTime(0.f)
    , m_fAnimationTime(0.f)
{
    DependsOn(imgui);
}

bool GITDCameraModule::Init()
{
    if (!FlyCameraModule::Init())
        return false;

    SetPosition(glm::vec3(-828.031738f, -651.508972f, -100.693771f));
    const glm::mat3 axes( // right, up and forward
         0.524057686f,   0.0577781796f, 0.849711359f,
        -0.155855492f,   0.987355292f,  0.0289840195f,
        -0.837296307f,  -0.147619948f,  0.526430249f
    );
    SetRotation(glm::mat4(glm::transpose(axes)));

    if (IsPlacedByCommandLine())
        RenderConfig::Camera::Animation = false;

    return true;
}

void GITDCameraModule::Update(const float fDeltaTime)
{
    FlyCameraModule::Update(fDeltaTime);

    if (!RenderConfig::Camera::Animation)
        return;

    if (IsUserInControl())
    {
        m_fIdleTime = 0.f;
        return;
    }

    m_fIdleTime += fDeltaTime;
    if (m_fIdleTime > RenderConfig::Camera::AnimationTimeout)
        Animate(fDeltaTime);
}

bool GITDCameraModule::AcceptsInput() const
{
    return !m_rImGui.HasFocus();
}

void GITDCameraModule::Animate(const float fDeltaTime)
{
    m_fAnimationTime += fDeltaTime;
    glm::vec3 perlinPos(
        m_tNoise.Get(m_fAnimationTime, 0.f),
        m_tNoise.Get(0.f, m_fAnimationTime),
        m_tNoise.Get(m_fAnimationTime, m_fAnimationTime));

    perlinPos = (perlinPos + 1.f) / 2.f;

    // Wrap around to 0.f when reaching 1.f
    perlinPos = glm::fract(perlinPos);

    const glm::vec3& boxMin = RenderConfig::Scene::WorldSpaceAABB.vMin;
    const glm::vec3 boxSize = RenderConfig::Scene::WorldSpaceAABB.vMax - boxMin;
    const glm::vec3 cameraPos = -glm::vec3(
        (boxSize.x * perlinPos.x + boxMin.x) * 1.5f,
        boxSize.y * (perlinPos.y - 0.15f) + boxMin.y,
        (boxSize.z * perlinPos.z + boxMin.z) * 0.9f
        );
    SetPosition(cameraPos);

    const glm::vec3 lookAtPos(
        RenderConfig::DirectionalLight::LightDir.x * 1500.f,
        std::max((boxSize.y / 1.75f + boxMin.y) / 1.75f, -cameraPos.y),
        0.f);

    LookAt(lookAtPos);
}
