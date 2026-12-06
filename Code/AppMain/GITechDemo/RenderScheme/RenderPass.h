#ifndef RENDER_PASS_H_
#define RENDER_PASS_H_

#include <vector>

#define IMPLEMENT_RENDER_PASS(Class) \
    public: \
    Class (const char* const passName, RenderPass* const parentPass); \
    ~ Class (); \
    protected: \
    void Update(const float fDeltaTime); \
    void Draw(); \
    void AllocateResources(); \
    void ReleaseResources();

namespace GITechDemoApp
{
    class RenderPass
    {
    public:
        RenderPass(const char* const passName, RenderPass* const parentPass);
        ~RenderPass();

        void AddChildPass(RenderPass* const childPass);
        const char* const GetPassName() const { return m_szPassName.c_str(); }
        const unsigned int GetPassNameHash() const { return m_nPassNameHash; }

        const std::vector<RenderPass*>&     GetChildren() const { return m_arrChildList; }

        const float GetLastCPUTimeMs() const { return (float)m_nCPUTicks / 1000.f; }

    protected:
        virtual void Update(const float fDeltaTime) {}
        virtual void Draw();

        virtual void AllocateResources();
        virtual void ReleaseResources();

        void DrawChildren();

    private:
        // Disallow some member functions
        RenderPass();
        RenderPass(const RenderPass&);
        void operator=(const RenderPass&) {}

        void AllocateChildrenResources();
        void ReleaseChildrenResources();

        std::string                 m_szPassName;
        unsigned int                m_nPassNameHash;
        std::vector<RenderPass*>    m_arrChildList;

        struct ScopedCPUTimer
        {
            ScopedCPUTimer(unsigned int& ticks);
            ~ScopedCPUTimer();

            unsigned int m_nStartTicks;
            unsigned int& m_nTicks;
        };

        unsigned int    m_nCPUTicks;

        friend class RenderScheme;
    };
}

#endif //RENDER_PASS_H_