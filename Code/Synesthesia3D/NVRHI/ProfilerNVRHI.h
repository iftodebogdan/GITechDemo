#ifndef PROFILERNVRHI_H
#define PROFILERNVRHI_H

#include "ResourceData.h"

#if ENABLE_NVRHI

#include "Profiler.h"

namespace Synesthesia3D
{
    class GPUProfileMarkerResultNVRHI : public GPUProfileMarkerResult
    {
    private:
        GPUProfileMarkerResultNVRHI(const char* const label, const unsigned long long frameIndex, const unsigned int frameSlot,
            const unsigned int beginTimestamp, const unsigned int endTimestamp);
        ~GPUProfileMarkerResultNVRHI();

        unsigned long long  m_nFrameIndex;      // Frame in which the timestamps were recorded
        unsigned int        m_nFrameSlot;       // Frame slot of the timestamp queries (see GPUTimestampQueriesNVRHI)
        unsigned int        m_nBeginTimestamp;  // Index of the begin timestamp in the frame slot
        unsigned int        m_nEndTimestamp;    // Index of the end timestamp in the frame slot
        bool                m_bEndWritten;      // Whether the end timestamp has been recorded (i.e. the marker was popped in the same frame)

        friend class ProfilerNVRHI;
    };

    /**
     * @brief   Profiler for the NVRHI backends.
     *
     * @details Profile markers are recorded as PIX/RenderDoc markers in the frame command list. GPU timings
     *          (markers pushed with issueGPUQuery == true) are measured with timestamp queries, provided by the
     *          graphics API specific renderer (see @ref GPUTimestampQueriesNVRHI), and become available a few
     *          frames later, once the GPU has finished the respective frames.
     */
    class ProfilerNVRHI : public Profiler
    {
    public:
        void PushProfileMarker(const char* const label, const bool issueGPUQuery = false);
        void PopProfileMarker();

    private:
        ProfilerNVRHI();
        ~ProfilerNVRHI();

        // Called by the renderer at the beginning of the frame (after the frame command list is opened)
        void IssueDisjointQueryBegin();
        // Called by the renderer at the end of the frame (before the frame command list is closed)
        void IssueDisjointQueryEnd();
        // Called by the renderer after the frame command list has been submitted
        void OnFrameSubmitted();

        void ReleaseGPUProfileMarkerResults();
        void UpdateGPUProfileMarkerResults();

        void ReleaseGPUProfileMarkerResults(const unsigned long long frameIndex);

        enum { MAX_FRAME_SLOTS = 8 };

        bool                m_bFrameActive;                         // Whether timestamps can be recorded for the current frame
        unsigned long long  m_nCurrentFrame;                        // Index of the current frame (see RendererNVRHI::GetFrameIndex())
        unsigned int        m_nCurrentFrameSlot;                    // Frame slot used by the current frame
        unsigned int        m_nTimestampsUsed;                      // Number of timestamps used by the current frame
        unsigned long long  m_nPendingFrame[MAX_FRAME_SLOTS];       // Frame submitted in each frame slot, waiting for results (0 if none)
        bool                m_bFrameResolved;                       // Whether the current frame's timestamps have been resolved
        unsigned long long  m_nFirstTimestamp;                      // First timestamp ever read, which start/end times are relative to
        unsigned int        m_nResultGeneration;                    // Incremented whenever all results are released

        friend class RendererNVRHI;
    };
}

#endif // ENABLE_NVRHI

#endif // PROFILERNVRHI_H
