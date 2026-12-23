/*=============================================================================
 * This file is part of the "GITechDemo" application
 * Copyright (C) Iftode Bogdan-Marius <iftode.bogdan@gmail.com>
 *
 *      File:   UIPass.cpp
 *      Author: Bogdan Iftode
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
=============================================================================*/

#include "stdafx.h"

#include <imgui.h>

#include <Synesthesia3D/Renderer.h>
#include <Synesthesia3D/Profiler.h>
#include <Synesthesia3D/ResourceManager.h>
#include <Synesthesia3D/Texture.h>
#include <Synesthesia3D/RenderTarget.h>
using namespace Synesthesia3D;

#include <Synesthesia3D/utils/Hash.h>

#include <SynesthesiaCore/Framework.h>
using namespace SynesthesiaCore;

#include "UIPass.h"
#include <SynesthesiaCore/App.h>
#include "AppResources.h"
#include "GITechDemo.h"
#include "FrameworkTypes.h"
#include "RenderScheme.h"
using namespace GITechDemoApp;

#define FRAMETIME_GRAPH_HEIGHT (100.f)
#define FRAMETIME_GRAPH_HISTORY (10.f)

#define STEP_FAST (10.f)
#define BUTTON_WIDTH (100.f)
#define ALPHA_PER_SECOND (5.f)
#define ALPHA_MIN (0.25f)

#define MARKER_RESULT_HISTORY (1.f)

static const string HumanReadableByteCount(unsigned long bytes)
{
    int i = 0;
    const char* units[] = { "B", "kB", "MB", "GB", "TB", "PB", "EB", "ZB", "YB" };
    float size = (float)bytes;
    while (size > 1024.f)
    {
        size /= 1024.f;
        i++;
    }
    std::ostringstream stringStream;
    stringStream.imbue(std::locale(""));
    stringStream << std::fixed << std::setprecision(2);
    if (i == 0)
    {
        stringStream << bytes << " " << units[i];
    }
    else
    {
        stringStream << roundf(size * 100.f) / 100.f << " " << units[i] << " (" << bytes << " " << units[0] << ")";
    }
    string string = stringStream.str();
    return string;
}

UIPass::UIPass(const char* const passName, RenderPass* const parentPass)
    : RenderPass(passName, parentPass)
    , m_nTextureViewerIdx(-1)
    , m_nSelectedMip(0)
    , m_nSelectedSlice(0)
    , m_fSelectedSlice(0.f)
    , m_nSelectedFace(0)
    , m_bChannelMask(true, true, true)
    , m_bShowAllParameters(false)
    , m_bShowProfiler(ENABLE_PROFILE_MARKERS)
    , m_bShowTextureViewer(false)
    , m_fAlpha(0.f)
{}

UIPass::~UIPass()
{}

void UIPass::Update(const float fDeltaTime)
{
    GITechDemo& app = *(GITechDemo*)AppMain;

    m_tCPUProfileMarkerResultHistory.Update(Time::GetRealDeltaTime());
    m_tGPUProfileMarkerResultHistory.Update(Time::GetRealDeltaTime());
    if (app.HasDisplayModeChanged())
        m_arrGPUFrametimeHistory.clear();

    m_fAlpha += (app.IsInputCaptured() ? ALPHA_PER_SECOND : -ALPHA_PER_SECOND) * Time::GetRealDeltaTime();
    m_fAlpha = Math::clamp(m_fAlpha, FLT_MIN, 1.f);

    ImGuiModule& imgui = app.GetImGui();
    imgui.BeginUI();
    SetupUI();
    imgui.EndUI();
    imgui.SetTextureView(m_nSelectedMip, m_nSelectedFace, m_fSelectedSlice);
}

void UIPass::Draw()
{
    ((GITechDemo*)AppMain)->GetImGui().DrawUI();
}

void UIPass::AddParameterInWindow(ArtistParameter* const param) const
{
    const ImGuiIO& io = ImGui::GetIO();

    switch (param->GetDataType())
    {
    case ArtistParameter::ArtistParameterDataType::APDT_FLOAT:
        ImGui::InputFloat(param->GetName().c_str(), &param->GetParameterAsFloat(), param->GetStepValue(), param->GetStepValue() * STEP_FAST);
        break;

    case ArtistParameter::ArtistParameterDataType::APDT_INT:
        ImGui::InputInt(param->GetName().c_str(), &param->GetParameterAsInt(), (int)param->GetStepValue(), (int)(param->GetStepValue() * STEP_FAST));
        break;

    case ArtistParameter::ArtistParameterDataType::APDT_BOOL:
        ImGui::Checkbox(param->GetName().c_str(), &param->GetParameterAsBool());
        break;

    case ArtistParameter::ArtistParameterDataType::APDT_DROPDOWN:
    {
        int dropdownItemCount = 0;
        while (param->GetParameterAsDropdownFncPtr()(AppMain, dropdownItemCount, nullptr)) // maybe limit this to something sensible?
        {
            dropdownItemCount++;
        };
        ImGui::Combo(param->GetName().c_str(), &param->GetDropdownIndex(), param->GetParameterAsDropdownFncPtr(), AppMain, dropdownItemCount);
        break;
    }

    default:
        assert(false);
        ImGui::TextDisabled(param->GetName().c_str());
    }

    if (ImGui::IsItemHovered())
    {
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(io.DisplaySize.x * 0.25f);
        ImGui::TextUnformatted(param->GetDescription().c_str());
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

void UIPass::CleanGPUProfileMarkerResultCache(const unsigned int passNameHash)
{
    // Clean up old cached profile marker results
    for (int i = (int)m_arrGPUProfileMarkerResultCache.size() - 1; i >= 0; i--)
    {
        if (passNameHash == m_arrGPUProfileMarkerResultCache[i].nameHash)
        {
            m_arrGPUProfileMarkerResultCache.erase(m_arrGPUProfileMarkerResultCache.begin() + i);
        }
    }
}

void UIPass::DrawGPUFrametimeGraph()
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    const ImGuiStyle& style = ImGui::GetStyle();

    float minTiming = FLT_MAX;
    float maxTiming = -FLT_MAX;

    // Update GPU frame time history buffer
    const GPUProfileMarkerResult* const rootMarker = RenderContext->GetProfiler()->RetrieveGPUProfileMarker(RenderScheme::GetRootPass().GetPassName());
    if (rootMarker)
    {
        const float rootTiming = rootMarker->GetTiming();
        const float rootStart = rootMarker->GetStart();
        m_arrGPUFrametimeHistory.push_back(GPUFrametimeHistoryEntry(rootTiming, rootStart));

        // Clean up entries older than FRAMETIME_GRAPH_HISTORY seconds
        for (int i = (int)m_arrGPUFrametimeHistory.size() - 1; i >= 0; i--)
        {
            if (m_arrGPUFrametimeHistory[i].start < rootStart - FRAMETIME_GRAPH_HISTORY * 1000000.f || m_arrGPUFrametimeHistory[i].start > rootStart)
            {
                m_arrGPUFrametimeHistory.erase(m_arrGPUFrametimeHistory.begin() + i);
            }
            else
            {
                if (m_arrGPUFrametimeHistory[i].timing < minTiming)
                {
                    minTiming = m_arrGPUFrametimeHistory[i].timing;
                }

                if (m_arrGPUFrametimeHistory[i].timing > maxTiming)
                {
                    maxTiming = m_arrGPUFrametimeHistory[i].timing;
                }
            }
        }
    }

    if (m_arrGPUFrametimeHistory.size() > 0)
    {
        const float widthFactor = Math::clamp((m_arrGPUFrametimeHistory.back().start - m_arrGPUFrametimeHistory.front().start) / (FRAMETIME_GRAPH_HISTORY * 1000000.f), 0.f, 1.f);
        const float width = ImGui::GetWindowWidth() - style.WindowPadding.x * 2.f;
        const float height = FRAMETIME_GRAPH_HEIGHT - ImGui::GetFontSize() * 2.f - style.WindowPadding.y * 2.f - style.FramePadding.y * 2.f;
        
        const ImVec2 graphSize(widthFactor * width, height);

        const float lineR = maxTiming > 1000.f / 60.f;
        const float lineG = maxTiming < 1000.f / 30.f;

        ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        ImGui::PushStyleColor(ImGuiCol_PlotLines, ImVec4(lineR, lineG, 0.0f, 1.f));

        ImGui::Text("%7.3f ms (%6.3f fps)", maxTiming, 1000.f / maxTiming);
        ImGui::SetCursorPosX((1.f - widthFactor) * width + style.WindowPadding.x);
        ImGui::PlotLines("", &(m_arrGPUFrametimeHistory[0].timing), (int)m_arrGPUFrametimeHistory.size(), 0, nullptr, minTiming, maxTiming, graphSize, sizeof(GPUFrametimeHistoryEntry));
        ImGui::Text("%7.3f ms (%6.3f fps)", minTiming, 1000.f / minTiming);

        ImGui::PopStyleColor();
        ImGui::PopStyleColor();
    }
}

void UIPass::DrawGPUProfileBars(const RenderPass* pass, const unsigned int level)
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    const ImGuiStyle& style = ImGui::GetStyle();

    if (pass == nullptr)
        pass = &RenderScheme::GetRootPass();

    if (pass)
    {
        const GPUProfileMarkerResult* const marker = RenderContext->GetProfiler()->RetrieveGPUProfileMarker(pass->GetPassName());
        float timing = marker ? marker->GetTiming() : 0.f;
        float start = marker ? marker->GetStart() : 0.f;
        float end = marker ? marker->GetEnd() : 0.f;

        const GPUProfileMarkerResult* const rootMarker = RenderContext->GetProfiler()->RetrieveGPUProfileMarker(RenderScheme::GetRootPass().GetPassName());
        float rootTiming = rootMarker ? rootMarker->GetTiming() : 0.f;
        float rootStart = rootMarker ? rootMarker->GetStart() : 0.f;
        float rootEnd = rootMarker ? rootMarker->GetEnd() : 0.f;

        if (level > 0 && timing > 0.f)
        {
            // Add this profile marker result to the cache
            if (start >= rootStart && end <= rootEnd)
            {
                CleanGPUProfileMarkerResultCache(pass->GetPassNameHash());

                // Profile marker result is from current frame
                m_arrGPUProfileMarkerResultCache.push_back(GPUProfileMarkerResultCacheEntry(pass->GetPassNameHash(), timing, start, end, rootTiming, rootStart, rootEnd));
            }
            else
            {
                // Profile marker result is from a future frame
                m_arrGPUProfileMarkerResultCache.push_back(GPUProfileMarkerResultCacheEntry(pass->GetPassNameHash(), timing, start, end, 0.f, 0.f, 0.f));
            }

            // Add root timings to incomplete cached profile marker results (if applicable)
            for (unsigned int i = 0; i < m_arrGPUProfileMarkerResultCache.size(); i++)
            {
                if (m_arrGPUProfileMarkerResultCache[i].rootTiming == 0.f)
                {
                    if (m_arrGPUProfileMarkerResultCache[i].start >= rootStart && m_arrGPUProfileMarkerResultCache[i].end <= rootEnd)
                    {
                        GPUProfileMarkerResultCacheEntry entry = m_arrGPUProfileMarkerResultCache[i];
                        entry.rootTiming = rootTiming;
                        entry.rootStart = rootStart;
                        entry.rootEnd = rootEnd;

                        CleanGPUProfileMarkerResultCache(entry.nameHash);

                        m_arrGPUProfileMarkerResultCache.push_back(entry);
                    }
                }
            }

            // This profile marker result is from a future frame so try and find an older profile marker result from the cache
            if (start > rootEnd)
            {
                for (int i = (int)m_arrGPUProfileMarkerResultCache.size() - 1; i >= 0; i--)
                {
                    if (pass->GetPassNameHash() == m_arrGPUProfileMarkerResultCache[i].nameHash && m_arrGPUProfileMarkerResultCache[i].rootTiming != 0.f)
                    {
                        timing = m_arrGPUProfileMarkerResultCache[i].timing;
                        start = m_arrGPUProfileMarkerResultCache[i].start;
                        end = m_arrGPUProfileMarkerResultCache[i].end;
                        rootTiming = m_arrGPUProfileMarkerResultCache[i].rootTiming;
                        rootStart = m_arrGPUProfileMarkerResultCache[i].rootStart;
                        rootEnd = m_arrGPUProfileMarkerResultCache[i].rootEnd;
                        break;
                    }
                }
            }

            float barLeft, barRight;
            Math::lerp(
                barLeft,
                (start - rootStart) / (rootEnd - rootStart),
                style.WindowPadding.x, ImGui::GetWindowWidth() - style.WindowPadding.x
            );
            Math::lerp(barRight,
                (end - rootStart) / (rootEnd - rootStart),
                style.WindowPadding.x, ImGui::GetWindowWidth() - style.WindowPadding.x
            );

            barLeft += 0.5f;
            barRight -= 0.5f;

            const float barHeight = ImGui::GetFontSize() + style.FramePadding.y * 2.f;
            ImVec2 barSize = ImVec2(barRight - barLeft, barHeight);

            ImGui::SetCursorPosX(barLeft);
            ImGui::SetCursorPosY((level - 1) * (barHeight + style.FramePadding.y) + style.WindowPadding.y);

            const unsigned int passNameHash = pass->GetPassNameHash();
            const float R = ((passNameHash & 0x000000FF) >> 0) / 255.f;
            const float G = ((passNameHash & 0x0000FF00) >> 8) / 255.f;
            const float B = ((passNameHash & 0x00FF0000) >> 16) / 255.f;
            const float luma = R * 0.299f + G * 0.587f + B * 0.114f;

            ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(R, G, B, 0.75f));
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(luma < 0.5f, luma < 0.5f, luma < 0.5f, 1.f));
            ImGui::PlotLines("", &timing, 0, 0, pass->GetPassName(), 0.f, 0.f, barSize);
            ImGui::PopStyleColor();
            ImGui::PopStyleColor();
        }

        for (unsigned int i = 0; i < (unsigned int)pass->GetSubpasses().size(); i++)
        {
            DrawGPUProfileBars(pass->GetSubpasses()[i], level + 1);
        }
    }
}

void UIPass::DrawCPUProfileDetails(const RenderPass* pass, const unsigned int level)
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    const ImGuiStyle& style = ImGui::GetStyle();

    const char* cpuSuffix = "";
    if (pass == nullptr)
    {
        pass = &RenderScheme::GetRootPass();
        cpuSuffix = " (CPU)";
    }

    if (pass)
    {
        const float timing = pass->GetLastCPUTimeMs();

        m_tCPUProfileMarkerResultHistory.AddMarkerResult(pass->GetPassNameHash(), timing);

        float average, min, max;
        m_tCPUProfileMarkerResultHistory.AggregateResults(pass->GetPassNameHash(), average, min, max);

        ImGui::Text("%s%s: %5.3f ms (min/avg/max %5.3f/%5.3f/%5.3f ms)", pass->GetPassName(), cpuSuffix, timing, min, average, max);

        for (unsigned int i = 0; i < (unsigned int)pass->GetSubpasses().size(); i++)
        {
            ImGui::Indent();
            DrawCPUProfileDetails(pass->GetSubpasses()[i], level + 1);
            ImGui::Unindent();
        }
    }
}

void UIPass::DrawGPUProfileDetails(const RenderPass* pass, const unsigned int level)
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    const ImGuiStyle& style = ImGui::GetStyle();

    const char* gpuSuffix = "";
    if (pass == nullptr)
    {
        pass = &RenderScheme::GetRootPass();
        gpuSuffix = " (GPU)";
    }

    if (pass)
    {
        const GPUProfileMarkerResult* const marker = RenderContext->GetProfiler()->RetrieveGPUProfileMarker(pass->GetPassName());
        const float timing = marker ? marker->GetTiming() : 0.f;

        m_tGPUProfileMarkerResultHistory.AddMarkerResult(pass->GetPassNameHash(), timing);

        float average, min, max;
        m_tGPUProfileMarkerResultHistory.AggregateResults(pass->GetPassNameHash(), average, min, max);

        ImGui::Text("%s%s: %5.3f ms (min/avg/max %5.3f/%5.3f/%5.3f ms)", pass->GetPassName(), gpuSuffix, timing, min, average, max);

        for (unsigned int i = 0; i < (unsigned int)pass->GetSubpasses().size(); i++)
        {
            ImGui::Indent();
            DrawGPUProfileDetails(pass->GetSubpasses()[i], level + 1);
            ImGui::Unindent();
        }
    }
}

void UIPass::SetupUI()
{
    Framework* const pFW = Framework::GetInstance();
    ImGuiIO& io = ImGui::GetIO();
    const ImGuiStyle& style = ImGui::GetStyle();

    // ImGui test window
    // bool show_test_window = false;
    // ImGui::SetNextWindowPos(ImVec2(650, 20), ImGuiCond_FirstUseEver);
    // ImGui::ShowTestWindow(&show_test_window);

    // Main menu + title bar
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, m_fAlpha);
    if (ImGui::BeginMainMenuBar())
    {
        if (ImGui::BeginMenu("Parameters"))
        {
            ImGui::MenuItem("All parameters", nullptr, &m_bShowAllParameters);

            ImGui::TreePush("Individual parameters");
            for (unsigned int itemIdx = 0; itemIdx < m_arrParamCategoryWindowStates.size(); itemIdx++)
            {
                ImGui::MenuItem(m_arrParamCategoryWindowStates[itemIdx].categoryName.c_str(), nullptr, &m_arrParamCategoryWindowStates[itemIdx].windowOpen);
            }
            ImGui::TreePop();

            ImGui::EndMenu();
        }

        bool pauseUpdate = pFW->IsUpdatePaused();
        ImGui::MenuItem(pauseUpdate ? "Unpause update" : "Pause update", nullptr, &pauseUpdate);
        pFW->PauseUpdate(pauseUpdate);

        ImGui::MenuItem(m_bShowProfiler ? "Hide profiler" : "Show profiler", "Debug/Profile only", &m_bShowProfiler, ENABLE_PROFILE_MARKERS);

    #if !ENABLE_PROFILE_MARKERS
        if (ImGui::IsItemHovered())
        {
            ImGui::BeginTooltip();
            ImGui::PushTextWrapPos(450.0f);
            ImGui::TextUnformatted("Profiler is only available on Debug and Profile builds.");
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        }
    #endif

        ImGui::MenuItem(m_bShowTextureViewer ? "Close texture viewer" : "Open texture viewer", nullptr, &m_bShowTextureViewer);

        if (ImGui::MenuItem("Quit", "Alt+F4"))
        {
            ImGui::OpenPopup("Quit?");
        }

        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 1.f);
        string title = string(Renderer::GetInstance()->GetAPIName()) + " | " + pFW->GetWindowTitle();
        ImGui::SetCursorPosX(ImGui::GetWindowWidth() - ImGui::CalcTextSize(title.c_str()).x - style.WindowPadding.x);
        ImGui::TextDisabled(title.c_str());
        ImGui::PopStyleVar();

        // Quit confirmation dialog
        ImGui::PushStyleColor(ImGuiCol_ModalWindowDarkening, ImVec4(0.1f, 0.1f, 0.1f, 0.75f));
        if (ImGui::BeginPopupModal("Quit?", NULL, ImGuiWindowFlags_AlwaysAutoResize))
        {


            ImGui::PushTextWrapPos((BUTTON_WIDTH + style.WindowPadding.x) * 2.f + style.FramePadding.x);
            ImGui::Text("Are you sure you want to exit the application?");
            ImGui::PopTextWrapPos();
            ImGui::Separator();

            if (ImGui::Button("Yes", ImVec2(BUTTON_WIDTH, 0))) { pFW->Quit(); }
            ImGui::SameLine();
            if (ImGui::Button("No", ImVec2(BUTTON_WIDTH, 0))) { ImGui::CloseCurrentPopup(); }
            ImGui::EndPopup();
        }
        ImGui::PopStyleColor();

        ImGui::EndMainMenuBar();
    }
    ImGui::PopStyleVar();

    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, Math::Max(m_fAlpha, ALPHA_MIN));
    if (!m_bShowAllParameters)
    {
        // Parameter windows (one per category)
        for (unsigned int catIdx = 0; catIdx < m_arrParamCategoryWindowStates.size(); catIdx++)
        {
            if (m_arrParamCategoryWindowStates[catIdx].windowOpen)
            {
                if (ImGui::Begin(m_arrParamCategoryWindowStates[catIdx].categoryName.c_str(), &m_arrParamCategoryWindowStates[catIdx].windowOpen, ImGuiWindowFlags_AlwaysAutoResize))
                {
                    for (unsigned int paramIdx = 0; paramIdx < ArtistParameter::GetParameterCount(); paramIdx++)
                    {
                        ArtistParameter* const param = ArtistParameter::GetParameterByIdx(paramIdx);
                        if (param->GetCategoryName() == m_arrParamCategoryWindowStates[catIdx].categoryName)
                        {
                            AddParameterInWindow(param);
                        }
                    }
                }
                ImGui::End();
            }
        }
    }
    else
    {
        if (ImGui::Begin("All parameters", &m_bShowAllParameters))
        {
            if (!ImGui::IsWindowCollapsed())
            {
                ImGui::SetWindowSize(ImVec2(0, io.DisplaySize.y * 0.9f));

                for (unsigned int catIdx = 0; catIdx < m_arrParamCategoryWindowStates.size(); catIdx++)
                {
                    ImGui::TextDisabled(m_arrParamCategoryWindowStates[catIdx].categoryName.c_str());
                    for (unsigned int paramIdx = 0; paramIdx < ArtistParameter::GetParameterCount(); paramIdx++)
                    {
                        ArtistParameter* const param = ArtistParameter::GetParameterByIdx(paramIdx);
                        if (param->GetCategoryName() == m_arrParamCategoryWindowStates[catIdx].categoryName)
                        {
                            AddParameterInWindow(param);
                        }
                    }
                    ImGui::Separator();
                }
            }
            else
            {
                ImGui::SetWindowSize(ImVec2(ImGui::GetWindowWidth(), io.DisplaySize.y * 0.9f));
            }
        }
        ImGui::End();
    }
    ImGui::PopStyleVar();

    if (m_bShowProfiler)
    {
        const float mainMenuBarHeight = ImGui::GetFontSize() + style.FramePadding.y;

        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 0.75f));
        if (ImGui::Begin("GPU frametime graph", &m_bShowProfiler, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs))
        {
            ImGui::SetWindowPos(ImVec2(style.WindowPadding.x, mainMenuBarHeight + style.WindowPadding.y));
            ImGui::SetWindowSize(ImVec2(io.DisplaySize.x - style.WindowPadding.x * 2.f, FRAMETIME_GRAPH_HEIGHT));
            DrawGPUFrametimeGraph();
            ImGui::End();
        }
        ImGui::PopStyleColor();

        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        if (ImGui::Begin("GPU Profiler Bars", &m_bShowProfiler, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs))
        {
            ImGui::SetWindowPos(ImVec2(style.WindowPadding.x, mainMenuBarHeight + FRAMETIME_GRAPH_HEIGHT + style.WindowPadding.y * 2.f));
            ImGui::SetWindowSize(ImVec2(io.DisplaySize.x - style.WindowPadding.x * 2.f, 0.f));
            DrawGPUProfileBars();
            ImGui::End();
        }
        ImGui::PopStyleColor();

        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 0.75f));
        if (ImGui::Begin("CPU Profiler Details", &m_bShowProfiler, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs))
        {
            ImGui::SetWindowPos(ImVec2(style.WindowPadding.x, io.DisplaySize.y - style.WindowPadding.y - ImGui::GetWindowHeight()));
            DrawCPUProfileDetails();
            ImGui::End();
        }
        if (ImGui::Begin("GPU Profiler Details", &m_bShowProfiler, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs))
        {
            ImGui::SetWindowPos(ImVec2(io.DisplaySize.x - style.WindowPadding.x - ImGui::GetWindowWidth(), io.DisplaySize.y - style.WindowPadding.y - ImGui::GetWindowHeight()));
            DrawGPUProfileDetails();
            ImGui::End();
        }
        ImGui::PopStyleColor();
    }

    if (m_bShowTextureViewer)
    {
        const float mainMenuBarHeight = ImGui::GetFontSize() + style.FramePadding.y;

        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 1.0f));
        if (ImGui::Begin("Texture viewer", &m_bShowProfiler, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize))
        {
            ImGui::SetWindowPos(ImVec2(style.WindowPadding.x, mainMenuBarHeight + style.WindowPadding.y));
            ImGui::SetWindowSize(ImVec2(io.DisplaySize.x - style.WindowPadding.x * 2.f, io.DisplaySize.y - style.WindowPadding.y * 2.f - mainMenuBarHeight));

            const Synesthesia3D::ResourceManager* const resMan = Renderer::GetInstance()->GetResourceManager();

            ThreadSafeList<RenderResource*>::Reader tRenderResourceListReader = RenderResource::GetResourceList().GetReader();
            const vector<RenderResource*>& arrRenderResourceList = tRenderResourceListReader.GetList();

            string texDesc;
            vector<s3dSampler> texList;
            for (unsigned int i = 0; i < arrRenderResourceList.size(); i++)
            {
                if (arrRenderResourceList[i]->GetResourceType() == RenderResource::RES_RENDERTARGET)
                {
                    const unsigned int targetCount = ((RenderTarget*)(arrRenderResourceList[i]))->GetRenderTarget()->GetTargetCount();
                    const bool hasDepth = ((RenderTarget*)(arrRenderResourceList[i]))->GetRenderTarget()->HasDepthBuffer();

                    for (unsigned int j = 0; j < targetCount; j++)
                    {
                        texList.push_back(((RenderTarget*)arrRenderResourceList[i])->GetRenderTarget()->GetColorBuffer(j));
                        texDesc += arrRenderResourceList[i]->GetDesc();
                        if (hasDepth)
                        {
                            texDesc += " - color";
                            if (targetCount > 1)
                            {
                                char num[3];
                                sprintf_s(num, " %d", j);
                                texDesc += num;
                            }
                        }
                        texDesc += '\0';
                    }

                    if (hasDepth)
                    {
                        texList.push_back(((RenderTarget*)arrRenderResourceList[i])->GetRenderTarget()->GetDepthBuffer());
                        texDesc += arrRenderResourceList[i]->GetDesc();
                        if (targetCount > 0)
                        {
                            texDesc += " - depth";
                        }
                        texDesc += '\0';
                    }
                }

                if (arrRenderResourceList[i]->GetResourceType() == RenderResource::RES_TEXTURE)
                {
                    texList.push_back(((Texture*)arrRenderResourceList[i])->GetTextureIndex());
                    texDesc += arrRenderResourceList[i]->GetDesc();
                    texDesc += '\0';
                }
            }

            const float viewerWidth = ImGui::GetWindowWidth() * 2.f / 3.f;
            const float viewerHeight = ImGui::GetWindowHeight() - ImGui::GetCursorPosY() - style.WindowPadding.y;
            const float viewerPosY = ImGui::GetCursorPosY();

            Synesthesia3D::Texture* const tex = m_nTextureViewerIdx >= 0 ? Renderer::GetInstance()->GetResourceManager()->GetTexture(texList[m_nTextureViewerIdx]) : nullptr;

            if (m_nTextureViewerIdx >= 0)
            {
                float imgWidth, imgHeight;

                if (tex->GetWidth() * viewerHeight / tex->GetHeight() > viewerWidth)
                {
                    imgWidth = viewerWidth;
                    imgHeight = tex->GetHeight() * viewerWidth / tex->GetWidth();
                    ImGui::SetCursorPosY(gmtl::Math::clamp((viewerHeight - imgHeight) * 0.5f, 0.f, viewerHeight));
                }
                else
                {
                    imgWidth = tex->GetWidth() * viewerHeight / tex->GetHeight();
                    imgHeight = viewerHeight;
                    ImGui::SetCursorPosX(gmtl::Math::clamp((viewerWidth - imgWidth) * 0.5f, 0.f, viewerWidth));
                }

                ImGui::Image(tex, ImVec2(imgWidth, imgHeight), ImVec2(0, 0), ImVec2(1, 1),
                    ImVec4(m_bChannelMask[0] ? 1.f : 0.f, m_bChannelMask[1] ? 1.f : 0.f, m_bChannelMask[2] ? 1.f : 0.f, 1.f), ImVec4(1, 0, 0, 1));
                const ImVec2 imgPos = ImGui::GetItemRectMin();

                if (ImGui::IsItemHovered() && AppMain->IsInputCaptured())
                {
                    ImGui::BeginTooltip();
                    float focus_sz = 32.0f;
                    float focus_x = ImGui::GetMousePos().x - imgPos.x - focus_sz * 0.5f; if (focus_x < 0.0f) focus_x = 0.0f; else if (focus_x > imgWidth - focus_sz) focus_x = imgWidth - focus_sz;
                    float focus_y = ImGui::GetMousePos().y - imgPos.y - focus_sz * 0.5f; if (focus_y < 0.0f) focus_y = 0.0f; else if (focus_y > imgHeight - focus_sz) focus_y = imgHeight - focus_sz;
                    //ImGui::Text("Min: (%d, %d)", int(round((focus_x * tex->GetWidth() / imgWidth))), int(round(focus_y * tex->GetHeight() / imgHeight)));
                    //ImGui::Text("Max: (%d, %d)", int(round((focus_x + focus_sz) * tex->GetWidth() / imgWidth)), int(round((focus_y + focus_sz) * tex->GetHeight() / imgHeight)));
                    ImVec2 uv0 = ImVec2((focus_x) / imgWidth, (focus_y) / imgHeight);
                    ImVec2 uv1 = ImVec2((focus_x + focus_sz) / imgWidth, (focus_y + focus_sz) / imgHeight);
                    ImGui::Image(tex, ImVec2(256, 256), uv0, uv1, ImVec4(m_bChannelMask[0] ? 1.f : 0.f, m_bChannelMask[1] ? 1.f : 0.f, m_bChannelMask[2] ? 1.f : 0.f, 1.f), ImColor(255, 255, 255, 128));
                    ImGui::EndTooltip();
                }
            }

            ImGui::SameLine();
            ImGui::SetCursorPos(ImVec2(viewerWidth + style.WindowPadding.x + style.FramePadding.x * 2.f, viewerPosY));

            if (ImGui::BeginChild("", ImVec2(viewerWidth / 2.f - style.WindowPadding.x - style.FramePadding.x * 4.f, viewerHeight)))
            {
                ImGui::Separator();
                ImGui::NewLine();

                ImGui::Text("Select texture");
                ImGui::PushItemWidth(ImGui::GetContentRegionAvailWidth());
                ImGui::Combo("Texture", &m_nTextureViewerIdx, texDesc.c_str(), INT_MAX);
                ImGui::PopItemWidth();

                if (tex)
                {
                    ImGui::NewLine();

                    ImGui::Text("Texture type: %s", Renderer::GetEnumString(tex->GetTextureType()));
                    ImGui::Text("Pixel format: %s", Renderer::GetEnumString(tex->GetPixelFormat()));
                    ImGui::Text("sRGB: %s", tex->GetSRGBEnabled() ? "true" : "false");
                    ImGui::Text("Bytes per pixel: %u B", Synesthesia3D::Texture::GetBytesPerPixel(tex->GetPixelFormat()));
                    ImGui::Text("Render target: %s", tex->IsRenderTarget() ? "true" : "false");
                    ImGui::Text("Depth/stencil: %s", tex->IsDepthStencil() ? "true" : "false");
                    ImGui::Text("Width: %u", tex->GetWidth());
                    ImGui::Text("Height: %u", tex->GetHeight());
                    ImGui::Text("Depth: %u", tex->GetDepth());
                    ImGui::Text("MIP count: %u", tex->GetMipCount());
                    ImGui::Text("Total size: %s", HumanReadableByteCount(tex->GetSize()).c_str());

                    if (tex->GetTextureType() == TT_CUBE)
                    {
                        ImGui::NewLine();
                        ImGui::Separator();
                        ImGui::NewLine();

                        ImGui::Text("Select cube face");
                        ImGui::PushItemWidth(ImGui::GetContentRegionAvailWidth());
                        ImGui::SliderInt("Face", &m_nSelectedFace, 0, FACE_MAX - 1, Renderer::GetEnumString((CubeFace)m_nSelectedFace));
                        ImGui::PopItemWidth();
                        ImGui::NewLine();

                        ImGui::Text("Face size (incl. MIPs): %s", HumanReadableByteCount(tex->GetCubeFaceOffset()).c_str());
                    }

                    if (tex->GetTextureType() == TT_3D)
                    {
                        ImGui::NewLine();
                        ImGui::Separator();
                        ImGui::NewLine();

                        ImGui::Text("Select depth slice");
                        ImGui::PushItemWidth(ImGui::GetContentRegionAvailWidth());
                        ImGui::SliderInt("Depth", &m_nSelectedSlice, 0, tex->GetDepth() - 1);
                        m_fSelectedSlice = (float)m_nSelectedSlice / (float)(tex->GetDepth() - 1);
                        ImGui::PopItemWidth();
                    }

                    if (tex->GetMipCount() > 1)
                    {
                        ImGui::NewLine();
                        ImGui::Separator();
                        ImGui::NewLine();

                        ImGui::Text("Select MIP level");
                        ImGui::PushItemWidth(ImGui::GetContentRegionAvailWidth());
                        ImGui::SliderInt("MIP", &m_nSelectedMip, 0, tex->GetMipCount() - 1);
                        ImGui::PopItemWidth();
                        ImGui::NewLine();

                        ImGui::Text("MIP width: %u", tex->GetWidth(m_nSelectedMip));
                        ImGui::Text("MIP height: %u", tex->GetHeight(m_nSelectedMip));
                        ImGui::Text("MIP depth: %u", tex->GetDepth(m_nSelectedMip));
                        ImGui::Text("MIP size: %s", HumanReadableByteCount(tex->GetMipSizeBytes(m_nSelectedMip)).c_str());
                    }

                    ImGui::NewLine();
                    ImGui::Separator();
                    ImGui::NewLine();

                    ImGui::Text("Sampler states:");
                    ImGui::NewLine();

                    ImGui::Text("Anisotropy: %u", tex->GetAnisotropy());
                    ImGui::Text("MIP bias: %u", tex->GetMipLodBias());
                    ImGui::Text("Filter: %s", Renderer::GetEnumString(tex->GetFilter()));
                    ImGui::Text("Addressing mode U: %s", Renderer::GetEnumString(tex->GetAddressingModeU()));
                    ImGui::Text("Addressing mode V: %s", Renderer::GetEnumString(tex->GetAddressingModeV()));
                    ImGui::Text("Addressing mode W: %s", Renderer::GetEnumString(tex->GetAddressingModeW()));
                    ImGui::Text("Border color: RGBA(%f, %f, %f, %f)",
                        tex->GetBorderColor()[0], tex->GetBorderColor()[1],
                        tex->GetBorderColor()[2], tex->GetBorderColor()[3]);

                    ImGui::NewLine();
                    ImGui::Text("Channel mask:");

                    ImGui::Checkbox("Red", &m_bChannelMask[0]);
                    ImGui::SameLine();
                    ImGui::Checkbox("Green", &m_bChannelMask[1]);
                    ImGui::SameLine();
                    ImGui::Checkbox("Blue", &m_bChannelMask[2]);
                }

                ImGui::NewLine();
                ImGui::Separator();
            }
            ImGui::EndChild();

            ImGui::End();
        }

        ImGui::PopStyleColor();
    }
}

void UIPass::AllocateResources()
{
#ifdef _DEBUG
    for (unsigned int i = 0; i < ArtistParameter::GetParameterCount() - 1; i++)
    {
        for (unsigned int j = i + 1; j < ArtistParameter::GetParameterCount(); j++)
        {
            // Due to a bug(?) in ImGui, we can't have a window with more than
            // one checkbox with the same labels, or the others won't work.
            assert(ArtistParameter::GetParameterByIdx(i)->GetName() != ArtistParameter::GetParameterByIdx(j)->GetName());
        }
    }
#endif

    for (unsigned int paramIdx = 0; paramIdx < ArtistParameter::GetParameterCount(); paramIdx++)
    {
        const ArtistParameter* const param = ArtistParameter::GetParameterByIdx(paramIdx);

        if (param)
        {
            bool found = false;
            for (unsigned int i = 0; i < m_arrParamCategoryWindowStates.size(); i++)
            {
                if (m_arrParamCategoryWindowStates[i].categoryName == param->GetCategoryName())
                {
                    found = true;
                }
            }

            if (!found)
            {
                m_arrParamCategoryWindowStates.push_back(ParamCategoryWindowState());
                m_arrParamCategoryWindowStates.back().categoryName = param->GetCategoryName();
                m_arrParamCategoryWindowStates.back().windowOpen = false;
            }
        }
    }
}

void UIPass::ReleaseResources()
{}

void ProfileMarkerResultHistory::Update(const float fDeltaTime)
{
    m_fTimeAccum += fDeltaTime;

    if (m_fTimeAccum >= MARKER_RESULT_HISTORY)
    {
        m_fTimeAccum = 0.f;
        m_nCurrBufferIdx = (m_nCurrBufferIdx + 1) % 2;
        m_arrGPUProfileMarkerResultAccumulator[m_nCurrBufferIdx].clear();
    }
}

void ProfileMarkerResultHistory::AggregateResults(const unsigned int passNameHash, float& average, float& min, float& max) const
{
    const int historyBufferIdx = (m_nCurrBufferIdx + 1) % 2;
    const auto& accumulator = m_arrGPUProfileMarkerResultAccumulator[historyBufferIdx].find(passNameHash);

    if (accumulator != m_arrGPUProfileMarkerResultAccumulator[historyBufferIdx].end())
    {
        average = accumulator->second.totalTime / accumulator->second.count;
        min = accumulator->second.minTime;
        max = accumulator->second.maxTime;
    }
    else
    {
        average = 0.f;
        min = 0.f;
        max = 0.f;
    }
}

void ProfileMarkerResultHistory::AddMarkerResult(const unsigned int passNameHash, const float timing)
{
    GPUProfileMarkerResultAccumulator& accumulator = m_arrGPUProfileMarkerResultAccumulator[m_nCurrBufferIdx][passNameHash];
    accumulator.totalTime += timing;
    accumulator.count++;
    accumulator.minTime = Math::Min(accumulator.minTime, timing);
    accumulator.maxTime = Math::Max(accumulator.maxTime, timing);
}
