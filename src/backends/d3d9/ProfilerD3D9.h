#ifndef PROFILINGD3D9_H
#define PROFILINGD3D9_H

#include <vector>
#include <stack>

#include <d3d9.h>

#include <Synesthesia3D/Profiler.h>

namespace Synesthesia3D
{
    struct DisjointQuery
    {
        LPDIRECT3DQUERY9 disjointQuery;
        LPDIRECT3DQUERY9 freqQuery;
    };

    class GPUProfileMarkerResultD3D9 : public GPUProfileMarkerResult
    {
    private:
        GPUProfileMarkerResultD3D9(const char* const label, DisjointQuery disjointQuery);
        ~GPUProfileMarkerResultD3D9();

        void IssueEndQuery();

        LPDIRECT3DQUERY9    m_pD3DBeginQuery;
        LPDIRECT3DQUERY9    m_pD3DEndQuery;
        DisjointQuery       m_tD3DDisjointQuery;

        friend class ProfilerD3D9;
    };

    class ProfilerD3D9 : public Profiler
    {
    public:
        void PushProfileMarker(const char* const label, const bool issueGPUQuery = false);
        void PopProfileMarker();

    private:
        ProfilerD3D9();
        ~ProfilerD3D9();

        void IssueDisjointQueryBegin();
        void IssueDisjointQueryEnd();

        void ReleaseGPUProfileMarkerResults();
        void UpdateGPUProfileMarkerResults();

        std::vector<DisjointQuery>              m_arrD3DDisjointQuery;
        std::stack<GPUProfileMarkerResultD3D9*>  m_arrGPUProfileMarkerD3D9Stack;

        static UINT64   ms_nFirstQueryBeginTime;

        friend class RendererD3D9;
    };
}

#endif // PROFILINGD3D9_H
