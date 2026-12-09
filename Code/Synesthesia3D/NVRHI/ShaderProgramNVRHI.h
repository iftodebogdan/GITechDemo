#ifndef SHADERPROGRAMNVRHI_H
#define SHADERPROGRAMNVRHI_H

#include "ResourceData.h"

#if ENABLE_NVRHI

#include <nvrhi/nvrhi.h>

#include "ShaderProgram.h"
#include "ShaderCompilerNVRHI.h"

namespace Synesthesia3D
{
    /**
     * @brief   Shader programs for the NVRHI backend.
     *
     * @details Shaders are compiled with FXC for Shader Model 5.0 on D3D11 and with DXC for Shader Model 6.0 on D3D12
     *          (DXIL) and Vulkan (SPIR-V), see @ref ShaderCompilerNVRHI and @ref RendererNVRHI::GetShaderBytecodeFormat().
     *          The engine doesn't provide a shader abstraction layer:
     *          shaders must be written in Shader Model 4+ syntax (separate textures and samplers), and can identify the
     *          target they're compiled for through these defines:
     *          - HLSL, and VERTEX or PIXEL (depending on the shader stage);
     *          - DEBUG (Debug and Profile builds);
     *          - NVRHI, and the graphics API: NVRHI_D3D11, NVRHI_D3D12 or NVRHI_VULKAN (see @ref RendererNVRHI::GetShaderTargetDefine()).
     *          D3D9 is never defined (the D3D9 backend defines it instead of NVRHI).
     *
     *          Constants are declared as structs inside cbuffers, and the CPU side copies of those structs use the
     *          Shader Model 3 register layout (i.e. each scalar, vector and matrix column is padded to a 16 byte
     *          register). Shader Model 5 uses tighter packing rules, so constants are repacked from the SM3 layout
     *          to the SM5 layout when they are committed.
     *
     *          Mapping to the base interface:
     *          - each cbuffer variable (e.g. 'FrameParams') is exposed as an IT_STRUCT/RT_FLOAT4 constant, whose
     *            register index is the index of the constant in the program's reflection table;
     *          - the base interface binds a texture and its sampler state together (D3D9 style). Textures and samplers
     *            are paired by name: a texture named 'Name.Texture' and a sampler named 'Name.Sampler' (which is what
     *            the compiler names the members of a global 'struct { Texture2D Texture; SamplerState Sampler; } Name;')
     *            are exposed as a single IT_SAMPLER* constant called 'Name', whose register index is the sampler's index
     *            (the s# slot on D3D), so that @ref Texture::Enable() and @ref SamplerState work the same way as on D3D9.
     *            The binding slots of the texture and sampler are tracked internally. Textures without a matching
     *            sampler, and vice versa, aren't supported.
     */
    class ShaderProgramNVRHI : public ShaderProgram
    {
    public:
        enum ComponentType : unsigned char
        {
            CT_FLOAT,
            CT_INT,
            CT_UINT,
            CT_BOOL
        };

        // Describes how to copy one SM3 register to its SM5 cbuffer location
        struct RepackEntry
        {
            unsigned int    nSrcOffset;     // Offset in the SM3 register image (CPU side struct)
            unsigned int    nDstOffset;     // Offset in the SM5 cbuffer
            unsigned char   nComponents;    // Number of 32 bit components to copy
            ComponentType   eType;          // Destination component type
        };

        struct ConstantBuffer
        {
            std::string                 szName;
            unsigned int                nSlot;              // Binding slot: b# (D3D) or binding number (SPIR-V)
            unsigned int                nSizeBytes;         // Size of the SM5 cbuffer, rounded up to 256 bytes
            std::vector<unsigned char>  arrData;            // CPU copy of the SM5 cbuffer contents
            nvrhi::BufferHandle         pBuffer;            // Volatile constant buffer
            bool                        bDirty;
            unsigned long long          nLastWrittenFrame;
            // Vulkan: NVRHI's volatile buffers have a fixed number of versions (one per write, reused once the GPU has
            // finished the command list which used it). The renderer grows it when a frame writes the buffer more often
            // than the versions can cover (see RendererNVRHI::WriteConstantBuffer()).
            unsigned int                nMaxVersions = 64;
            unsigned int                nWritesThisFrame = 0;
            unsigned long long          nWritesFrame = ~0ull;
        };

        struct Constant
        {
            std::string                 szName;
            InputType                   eInputType;
            unsigned int                nRows;
            unsigned int                nColumns;
            unsigned int                nArrayElements;
            unsigned int                nStructMembers;
            unsigned int                nRegisterCount;     // Number of SM3 registers
            unsigned int                nConstantBuffer;    // Index in m_arrConstantBuffers
            std::vector<RepackEntry>    arrRepack;
        };

        struct Sampler
        {
            std::string             szName;
            InputType               eInputType;
            // Index in the base interface's texture/sampler state slots (< MAX_NUM_PSAMPLERS): the s# register (D3D),
            // or the index of the sampler in binding order (SPIR-V, where binding numbers are shared by all resources)
            unsigned int            nSamplerIndex;
            unsigned int            nSamplerSlot;   // Binding slot of the sampler: s# (D3D) or binding number (SPIR-V)
            unsigned int            nTextureSlot;   // Binding slot of the texture: t# (D3D) or binding number (SPIR-V)
            nvrhi::TextureDimension eDimension;
        };

        struct InputSignatureElement
        {
            std::string     szSemanticName;
            unsigned int    nSemanticIndex;
            unsigned int    nComponentCount;
            unsigned int    nComponentType; // D3D_REGISTER_COMPONENT_TYPE
            unsigned int    nLocation;      // Input location (SPIR-V; Vulkan matches vertex attributes by location), or ~0u (D3D)
        };

        nvrhi::IShader* const GetShaderNVRHI() const { return m_pShader; }
        nvrhi::IBindingLayout* const GetBindingLayout() const { return m_pBindingLayout; }
        std::vector<ConstantBuffer>& GetConstantBuffers() { return m_arrConstantBuffers; }
        const std::vector<Sampler>& GetSamplers() const { return m_arrSamplers; }
        const std::vector<InputSignatureElement>& GetInputSignature() const { return m_arrInputSignature; }

        // GPU objects (shader, binding layout, constant buffers) are created from the compiled bytecode, so that they can
        // be recreated (e.g. after the device is removed) without recompiling, which could change the layout of the inputs
        void CreateDeviceObjects();
        void ReleaseDeviceObjects();

        // (Re)creates the GPU buffer of one of the program's constant buffers (e.g. with more versions, see ConstantBuffer)
        static void CreateConstantBufferObject(ConstantBuffer& cb);

    private:
        ShaderProgramNVRHI(const ShaderProgramType programType, const char* srcData = "", const char* entryPoint = "", const char* profile = "");
        ~ShaderProgramNVRHI();

        void Enable(ShaderInput* const shaderInput) override;
        void Disable() override;
        const bool Compile(const char* filePath, const char* entryPoint = "") override;

        void Bind() override;
        void Unbind() override;

        const unsigned int GetConstantCount() const override;
        const char* GetConstantName(const unsigned int handle) const override;
        const InputType GetConstantType(const unsigned int handle) const override;
        const RegisterType GetConstantRegisterType(const unsigned int handle) const override;
        const unsigned int GetConstantRegisterIndex(const unsigned int handle) const override;
        const unsigned int GetConstantRegisterCount(const unsigned int handle) const override;
        const unsigned int GetConstantRowCount(const unsigned int handle) const override;
        const unsigned int GetConstantColumnCount(const unsigned int handle) const override;
        const unsigned int GetConstantArrayElementCount(const unsigned int handle) const override;
        const unsigned int GetConstantStructMemberCount(const unsigned int handle) const override;
        const unsigned int GetConstantSizeBytes(const unsigned int handle) const override;

        void SetFloat(const unsigned int registerIndex, const float* const data, const unsigned int registerCount) override;
        void SetInt(const unsigned int registerIndex, const int* const data, const unsigned int registerCount) override;
        void SetBool(const unsigned int registerIndex, const bool* const data, const unsigned int registerCount) override;
        void SetTexture(const unsigned int registerIndex, const Texture* const tex) override;

        const bool Reflect(const ShaderBytecodeFormat format, const ShaderCompileResult& result);
        void ReleaseShader();

        nvrhi::ShaderHandle                 m_pShader;
        nvrhi::BindingLayoutHandle          m_pBindingLayout;

        std::vector<unsigned char>          m_arrBytecode;
        nvrhi::ShaderType                   m_eShaderType = nvrhi::ShaderType::None;
        std::string                         m_szDebugName;
        std::string                         m_szCompiledEntryPoint;

        std::vector<ConstantBuffer>         m_arrConstantBuffers;
        std::vector<Constant>               m_arrConstants;
        std::vector<Sampler>                m_arrSamplers;
        std::vector<InputSignatureElement>  m_arrInputSignature;

        friend class ResourceManagerNVRHI;
    };
}

#endif // ENABLE_NVRHI

#endif // SHADERPROGRAMNVRHI_H
