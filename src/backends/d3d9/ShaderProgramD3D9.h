#ifndef SHADERPROGRAMD3D9_H
#define SHADERPROGRAMD3D9_H

#include <d3dx9.h>

#include <Synesthesia3D/ShaderProgram.h>

namespace Synesthesia3D
{
    class Texture;

    class ShaderProgramD3D9 : public ShaderProgram
    {
    private:
        ShaderProgramD3D9(const ShaderProgramType programType, const char* srcData = "", const char* entryPoint = "", const char* profile = "");
        ~ShaderProgramD3D9();

        void Enable(ShaderInput* const shaderInput);
        void Disable();
        const bool Compile(const char* filePath, const char* entryPoint = "");
        
        void Bind();
        void Unbind();

        const unsigned int GetConstantCount() const;
        const char* GetConstantName(const unsigned int handle) const;
        const InputType GetConstantType(const unsigned int handle) const;
        const RegisterType GetConstantRegisterType(const unsigned int handle) const;
        const unsigned int GetConstantRegisterIndex(const unsigned int handle) const;
        const unsigned int GetConstantRegisterCount(const unsigned int handle) const;
        const unsigned int GetConstantRowCount(const unsigned int handle) const;
        const unsigned int GetConstantColumnCount(const unsigned int handle) const;
        const unsigned int GetConstantArrayElementCount(const unsigned int handle) const;
        const unsigned int GetConstantStructMemberCount(const unsigned int handle) const;
        const unsigned int GetConstantSizeBytes(const unsigned int handle) const;

        void SetFloat(const unsigned int registerIndex, const float* const data, const unsigned int registerCount);
        void SetInt(const unsigned int registerIndex, const int* const data, const unsigned int registerCount);
        void SetBool(const unsigned int registerIndex, const bool* const data, const unsigned int registerCount);
        void SetTexture(const unsigned int registerIndex, const Texture* const tex);

        IDirect3DVertexShader9* m_pVertexShader;
        IDirect3DPixelShader9* m_pPixelShader;
        LPD3DXCONSTANTTABLE m_pConstantTable;

        friend class ResourceManagerD3D9;
    };
}

#endif // SHADERPROGRAMD3D9_H