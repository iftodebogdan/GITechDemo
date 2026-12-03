/**
 * @file        ProfilerNVRHI.cpp
 *
 * @note        This file is part of the "Synesthesia3D" graphics engine
 *
 * @copyright   Copyright (C) Iftode Bogdan-Marius <iftode.bogdan@gmail.com>
 *
 * @copyright
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 * @copyright
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 * @copyright
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include "stdafx.h"

#include "ProfilerNVRHI.h"
using namespace Synesthesia3D;

#if ENABLE_NVRHI

#include "RendererNVRHI.h"

#if ENABLE_PROFILE_MARKERS
namespace
{
    // Markers can be pushed from any thread and outside of a frame (e.g. while loading resources),
    // in which case they are not recorded in the frame command list. Keep track of which pushes were
    // recorded (one bit per nesting level), so that pops remain balanced.
    thread_local unsigned long long tl_nMarkerRecordedMask = 0;
    thread_local unsigned int tl_nMarkerDepth = 0;
    const unsigned int MAX_MARKER_DEPTH = 64;
}
#endif

ProfilerNVRHI::ProfilerNVRHI()
{

}

ProfilerNVRHI::~ProfilerNVRHI()
{

}

void ProfilerNVRHI::PushProfileMarker(const char* const label, const bool issueGPUQuery)
{
#if ENABLE_PROFILE_MARKERS
    Profiler::PushProfileMarker(label, issueGPUQuery);

    RendererNVRHI* const renderer = RendererNVRHI::GetInstance();
    const bool record = renderer && renderer->IsRecordingFrame() && renderer->IsRenderThread() && tl_nMarkerDepth < MAX_MARKER_DEPTH;
    if (record)
        renderer->GetFrameCommandList()->beginMarker(label);

    if (tl_nMarkerDepth < MAX_MARKER_DEPTH)
    {
        const unsigned long long bit = 1ull << tl_nMarkerDepth;
        tl_nMarkerRecordedMask = record ? (tl_nMarkerRecordedMask | bit) : (tl_nMarkerRecordedMask & ~bit);
    }
    tl_nMarkerDepth++;
#endif
}

void ProfilerNVRHI::PopProfileMarker()
{
#if ENABLE_PROFILE_MARKERS
    Profiler::PopProfileMarker();

    assert(tl_nMarkerDepth > 0);
    if (tl_nMarkerDepth == 0)
        return;

    tl_nMarkerDepth--;
    const bool recorded = tl_nMarkerDepth < MAX_MARKER_DEPTH && (tl_nMarkerRecordedMask & (1ull << tl_nMarkerDepth)) != 0;

    RendererNVRHI* const renderer = RendererNVRHI::GetInstance();
    if (recorded && renderer && renderer->IsRecordingFrame())
        renderer->GetFrameCommandList()->endMarker();
#endif
}

void ProfilerNVRHI::IssueDisjointQueryBegin()
{
#if ENABLE_PROFILE_MARKERS

#endif
}

void ProfilerNVRHI::IssueDisjointQueryEnd()
{
#if ENABLE_PROFILE_MARKERS
    UpdateGPUProfileMarkerResults();
#endif
}

void ProfilerNVRHI::ReleaseGPUProfileMarkerResults()
{
#if ENABLE_PROFILE_MARKERS
    Profiler::ReleaseGPUProfileMarkerResults();
#endif
}

void ProfilerNVRHI::UpdateGPUProfileMarkerResults()
{
#if ENABLE_PROFILE_MARKERS
    // Cleanup old timestamps
    Profiler::UpdateGPUProfileMarkerResults();
#endif
}

GPUProfileMarkerResultNVRHI::GPUProfileMarkerResultNVRHI(const char* const label, DisjointQueryNVRHI disjointQuery)
    : GPUProfileMarkerResult(label)
{
#if ENABLE_PROFILE_MARKERS

#endif
}

GPUProfileMarkerResultNVRHI::~GPUProfileMarkerResultNVRHI()
{

}

void GPUProfileMarkerResultNVRHI::IssueEndQuery()
{
#if ENABLE_PROFILE_MARKERS

#endif
}

#endif // ENABLE_NVRHI
