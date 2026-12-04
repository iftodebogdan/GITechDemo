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
    // NB: plain arrays (no dynamic initialization), so that no memory is allocated per thread.
    const unsigned int MAX_MARKER_DEPTH = 64;
    thread_local unsigned long long tl_nMarkerRecordedMask = 0;
    thread_local unsigned int tl_nMarkerDepth = 0;

    // GPU timing results of the pushed markers (nullptr if no timestamps were recorded), along with
    // the result generation at the time of the push (results may be released between push and pop).
    thread_local GPUProfileMarkerResultNVRHI* tl_pMarkerResult[MAX_MARKER_DEPTH] = {};
    thread_local unsigned int tl_nMarkerResultGeneration[MAX_MARKER_DEPTH] = {};
}
#endif

ProfilerNVRHI::ProfilerNVRHI()
    : m_bFrameActive(false)
    , m_nCurrentFrame(0)
    , m_nCurrentFrameSlot(0)
    , m_nTimestampsUsed(0)
    , m_bFrameResolved(false)
    , m_nFirstTimestamp(0)
    , m_nResultGeneration(0)
{
    for (unsigned int slot = 0; slot < MAX_FRAME_SLOTS; slot++)
        m_nPendingFrame[slot] = 0;
}

ProfilerNVRHI::~ProfilerNVRHI()
{

}

void ProfilerNVRHI::PushProfileMarker(const char* const label, const bool issueGPUQuery)
{
#if ENABLE_PROFILE_MARKERS
    const std::lock_guard<std::recursive_mutex> lock(m_tProfileMarkerMutex);

    Profiler::PushProfileMarker(label, issueGPUQuery);

    RendererNVRHI* const renderer = RendererNVRHI::GetInstance();
    const bool record = renderer && renderer->IsRecordingFrame() && renderer->IsRenderThread() && tl_nMarkerDepth < MAX_MARKER_DEPTH;
    if (record)
        renderer->GetFrameCommandList()->beginMarker(label);

    // GPU timings: reserve the begin and end timestamps and record the begin timestamp
    GPUProfileMarkerResultNVRHI* result = nullptr;
    GPUTimestampQueriesNVRHI* const timestampQueries = renderer ? renderer->GetGPUTimestampQueries() : nullptr;
    if (record && issueGPUQuery && m_bFrameActive && timestampQueries &&
        m_nTimestampsUsed + 2 <= timestampQueries->GetTimestampsPerFrameSlot())
    {
        result = new GPUProfileMarkerResultNVRHI(label, m_nCurrentFrame, m_nCurrentFrameSlot, m_nTimestampsUsed, m_nTimestampsUsed + 1);
        m_nTimestampsUsed += 2;

        timestampQueries->WriteTimestamp(renderer->GetFrameCommandList(), result->m_nFrameSlot, result->m_nBeginTimestamp);
        m_arrGPUProfileMarkerResult.push_back(result);
    }

    if (tl_nMarkerDepth < MAX_MARKER_DEPTH)
    {
        const unsigned long long bit = 1ull << tl_nMarkerDepth;
        tl_nMarkerRecordedMask = record ? (tl_nMarkerRecordedMask | bit) : (tl_nMarkerRecordedMask & ~bit);
        tl_pMarkerResult[tl_nMarkerDepth] = result;
        tl_nMarkerResultGeneration[tl_nMarkerDepth] = m_nResultGeneration;
    }
    tl_nMarkerDepth++;
#endif
}

void ProfilerNVRHI::PopProfileMarker()
{
#if ENABLE_PROFILE_MARKERS
    const std::lock_guard<std::recursive_mutex> lock(m_tProfileMarkerMutex);

    Profiler::PopProfileMarker();

    assert(tl_nMarkerDepth > 0);
    if (tl_nMarkerDepth == 0)
        return;

    tl_nMarkerDepth--;
    const bool recorded = tl_nMarkerDepth < MAX_MARKER_DEPTH && (tl_nMarkerRecordedMask & (1ull << tl_nMarkerDepth)) != 0;

    RendererNVRHI* const renderer = RendererNVRHI::GetInstance();
    if (recorded && renderer && renderer->IsRecordingFrame())
    {
        // GPU timings: record the end timestamp (only if the marker was pushed in the same frame and the result still exists)
        GPUProfileMarkerResultNVRHI* const result = tl_nMarkerDepth < MAX_MARKER_DEPTH ? tl_pMarkerResult[tl_nMarkerDepth] : nullptr;
        GPUTimestampQueriesNVRHI* const timestampQueries = renderer->GetGPUTimestampQueries();
        if (result && timestampQueries && m_bFrameActive &&
            tl_nMarkerResultGeneration[tl_nMarkerDepth] == m_nResultGeneration &&
            result->m_nFrameIndex == m_nCurrentFrame)
        {
            timestampQueries->WriteTimestamp(renderer->GetFrameCommandList(), result->m_nFrameSlot, result->m_nEndTimestamp);
            result->m_bEndWritten = true;
        }

        renderer->GetFrameCommandList()->endMarker();
    }

    if (tl_nMarkerDepth < MAX_MARKER_DEPTH)
        tl_pMarkerResult[tl_nMarkerDepth] = nullptr;
#endif
}

void ProfilerNVRHI::IssueDisjointQueryBegin()
{
#if ENABLE_PROFILE_MARKERS
    const std::lock_guard<std::recursive_mutex> lock(m_tProfileMarkerMutex);

    m_bFrameActive = false;
    m_bFrameResolved = false;
    m_nTimestampsUsed = 0;

    RendererNVRHI* const renderer = RendererNVRHI::GetInstance();
    GPUTimestampQueriesNVRHI* const timestampQueries = renderer->GetGPUTimestampQueries();
    if (!timestampQueries)
        return;

    const unsigned int frameSlotCount = Math::Min((unsigned int)MAX_FRAME_SLOTS, timestampQueries->GetFrameSlotCount());
    m_nCurrentFrame = renderer->GetFrameIndex();
    m_nCurrentFrameSlot = (unsigned int)(m_nCurrentFrame % frameSlotCount);

    // The frame slot is about to be reused, so its previous results need to be read beforehand
    if (m_nPendingFrame[m_nCurrentFrameSlot] != 0)
    {
        UpdateGPUProfileMarkerResults();

        // Still not available (shouldn't happen with frame pacing in place): discard them
        if (m_nPendingFrame[m_nCurrentFrameSlot] != 0)
        {
            ReleaseGPUProfileMarkerResults(m_nPendingFrame[m_nCurrentFrameSlot]);
            m_nPendingFrame[m_nCurrentFrameSlot] = 0;
        }
    }

    m_bFrameActive = true;

    timestampQueries->BeginFrame(renderer->GetFrameCommandList(), m_nCurrentFrameSlot);
#endif
}

void ProfilerNVRHI::IssueDisjointQueryEnd()
{
#if ENABLE_PROFILE_MARKERS
    const std::lock_guard<std::recursive_mutex> lock(m_tProfileMarkerMutex);

    RendererNVRHI* const renderer = RendererNVRHI::GetInstance();
    GPUTimestampQueriesNVRHI* const timestampQueries = renderer->GetGPUTimestampQueries();
    if (timestampQueries && m_bFrameActive)
    {
        // Also called without any timestamps, to end what BeginFrame() started
        timestampQueries->Resolve(renderer->GetFrameCommandList(), m_nCurrentFrameSlot, m_nTimestampsUsed);
        m_bFrameResolved = m_nTimestampsUsed > 0;
    }

    m_bFrameActive = false;
#endif
}

void ProfilerNVRHI::OnFrameSubmitted()
{
#if ENABLE_PROFILE_MARKERS
    const std::lock_guard<std::recursive_mutex> lock(m_tProfileMarkerMutex);

    RendererNVRHI* const renderer = RendererNVRHI::GetInstance();
    GPUTimestampQueriesNVRHI* const timestampQueries = renderer->GetGPUTimestampQueries();
    if (timestampQueries && m_bFrameResolved)
    {
        timestampQueries->SignalFrameSubmitted(m_nCurrentFrame);
        m_nPendingFrame[m_nCurrentFrameSlot] = m_nCurrentFrame;
        m_bFrameResolved = false;
    }

    UpdateGPUProfileMarkerResults();
#endif
}

void ProfilerNVRHI::ReleaseGPUProfileMarkerResults()
{
#if ENABLE_PROFILE_MARKERS
    const std::lock_guard<std::recursive_mutex> lock(m_tProfileMarkerMutex);

    Profiler::ReleaseGPUProfileMarkerResults();

    for (unsigned int slot = 0; slot < MAX_FRAME_SLOTS; slot++)
        m_nPendingFrame[slot] = 0;

    // The timestamp queries may be recreated (e.g. device removal), in which case timestamps have a different origin
    m_nFirstTimestamp = 0;

    // Invalidates the results referenced by markers which haven't been popped yet
    m_nResultGeneration++;
#endif
}

void ProfilerNVRHI::ReleaseGPUProfileMarkerResults(const unsigned long long frameIndex)
{
#if ENABLE_PROFILE_MARKERS
    for (int i = (int)m_arrGPUProfileMarkerResult.size() - 1; i >= 0; i--)
    {
        GPUProfileMarkerResultNVRHI* const result = static_cast<GPUProfileMarkerResultNVRHI*>(m_arrGPUProfileMarkerResult[i]);
        if (result && result->m_nFrameIndex == frameIndex && result->m_eStatus == GPUProfileMarkerResult::GPMRS_ISSUED)
        {
            delete result;
            m_arrGPUProfileMarkerResult.erase(m_arrGPUProfileMarkerResult.begin() + i);
        }
    }
#endif
}

void ProfilerNVRHI::UpdateGPUProfileMarkerResults()
{
#if ENABLE_PROFILE_MARKERS
    const std::lock_guard<std::recursive_mutex> lock(m_tProfileMarkerMutex);

    RendererNVRHI* const renderer = RendererNVRHI::GetInstance();
    GPUTimestampQueriesNVRHI* const timestampQueries = renderer ? renderer->GetGPUTimestampQueries() : nullptr;

    if (timestampQueries)
    {
        for (unsigned int slot = 0; slot < MAX_FRAME_SLOTS; slot++)
        {
            const unsigned long long frameIndex = m_nPendingFrame[slot];
            if (frameIndex == 0 || !timestampQueries->IsFrameComplete(frameIndex))
                continue;

            const unsigned long long* const timestamps = timestampQueries->GetTimestamps(slot);
            const double frequency = (double)timestampQueries->GetFrequency(slot);

            // Unreliable timestamps (e.g. D3D11 disjoint frame): discard the frame's results
            if (!timestamps || frequency <= 0.0)
            {
                ReleaseGPUProfileMarkerResults(frameIndex);
                m_nPendingFrame[slot] = 0;
                continue;
            }

            for (int i = 0; i < (int)m_arrGPUProfileMarkerResult.size(); i++)
            {
                GPUProfileMarkerResultNVRHI* const result = static_cast<GPUProfileMarkerResultNVRHI*>(m_arrGPUProfileMarkerResult[i]);
                if (!result || result->m_nFrameIndex != frameIndex || result->m_eStatus != GPUProfileMarkerResult::GPMRS_ISSUED)
                    continue;

                // The marker wasn't popped in the frame it was pushed in, so there is no end timestamp
                if (!result->m_bEndWritten)
                {
                    delete result;
                    m_arrGPUProfileMarkerResult.erase(m_arrGPUProfileMarkerResult.begin() + i);
                    i--;
                    continue;
                }

                const unsigned long long begin = timestamps[result->m_nBeginTimestamp];
                const unsigned long long end = timestamps[result->m_nEndTimestamp];

                if (m_nFirstTimestamp == 0)
                    m_nFirstTimestamp = begin;

                // Same units as the D3D9 backend: start/end in microseconds (relative to the
                // first timestamp), duration in milliseconds
                result->m_fStart = begin > m_nFirstTimestamp ? (float)((double)(begin - m_nFirstTimestamp) * 1000000.0 / frequency) : 0.f;
                result->m_fEnd = end > m_nFirstTimestamp ? (float)((double)(end - m_nFirstTimestamp) * 1000000.0 / frequency) : 0.f;
                result->m_fTime = end > begin ? (float)((double)(end - begin) * 1000.0 / frequency) : 0.f;

                if (result->m_fTime < 0.0001f)
                    result->m_fTime = 0.f;

                result->m_eStatus = GPUProfileMarkerResult::GPMRS_VALID;
            }

            m_nPendingFrame[slot] = 0;
        }
    }

    // Only keep the latest valid result of each marker
    Profiler::UpdateGPUProfileMarkerResults();
#endif
}

GPUProfileMarkerResultNVRHI::GPUProfileMarkerResultNVRHI(const char* const label, const unsigned long long frameIndex, const unsigned int frameSlot,
    const unsigned int beginTimestamp, const unsigned int endTimestamp)
    : GPUProfileMarkerResult(label)
    , m_nFrameIndex(frameIndex)
    , m_nFrameSlot(frameSlot)
    , m_nBeginTimestamp(beginTimestamp)
    , m_nEndTimestamp(endTimestamp)
    , m_bEndWritten(false)
{
}

GPUProfileMarkerResultNVRHI::~GPUProfileMarkerResultNVRHI()
{

}

#endif // ENABLE_NVRHI
