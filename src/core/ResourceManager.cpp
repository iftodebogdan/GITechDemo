#include "stdafx.h"

#include <Synesthesia3D/VertexFormat.h>
#include <Synesthesia3D/IndexBuffer.h>
#include <Synesthesia3D/VertexBuffer.h>
#include <Synesthesia3D/ShaderInput.h>
#include <Synesthesia3D/ShaderProgram.h>
#include <Synesthesia3D/Texture.h>
#include <Synesthesia3D/RenderTarget.h>
#include <Synesthesia3D/Renderer.h>
#include <Synesthesia3D/ResourceManager.h>
#include <Synesthesia3D/Profiler.h>
using namespace Synesthesia3D;

#include <fstream>

#include "utils/Debug.h"
#include "utils/ResourcePool.h"

#include <lz4/lz4hc.h>

struct membuf : std::streambuf {
    membuf(char const* base, size_t size) {
        char* p(const_cast<char*>(base));
        this->setg(p, p, p + size);
    }
};

struct imemstream : virtual membuf, std::istream {
    imemstream(char const* base, size_t size)
        : membuf(base, size)
        , std::istream(static_cast<std::streambuf*>(this)) {
    }
};

struct ResourceManager::ResourcePools
{
    ResourcePool<VertexFormat>      tVertexFormats;
    ResourcePool<IndexBuffer>       tIndexBuffers;
    ResourcePool<VertexBuffer>      tVertexBuffers;
    ResourcePool<ShaderInput>       tShaderInputs;
    ResourcePool<ShaderProgram>     tShaderPrograms;
    ResourcePool<Texture>           tTextures;
    ResourcePool<RenderTarget>      tRenderTargets;
    ResourcePool<Model>             tModels;

    template <typename T>
    static const Handle<T> Add(T* const resource, ResourcePool<T>& pool)
    {
        const Handle<T> handle = pool.Add(resource);
        if (!handle)
            delete resource;

        return handle;
    }

    template <typename T>
    static void Release(const Handle<T>& handle, ResourcePool<T>& pool)
    {
        T* const resource = pool.Remove(handle);
        assert(resource || !handle); // Was this resource already released?
        delete resource;
    }

    template <typename T>
    static void Release(Handle<T>& handle, ResourcePool<T>& pool)
    {
        const Handle<T> released = handle;
        handle = NullHandle;
        Release(released, pool);
    }

    template <typename T>
    static void ReleaseAll(ResourcePool<T>& pool)
    {
        for (T* const resource : pool.RemoveAll())
            delete resource;
    }

    template <typename T>
    static void BindAll(const ResourcePool<T>& pool)
    {
        pool.ForEach([](T& resource) { resource.Bind(); });
    }

    template <typename T>
    static void UnbindAll(const ResourcePool<T>& pool)
    {
        pool.ForEach([](T& resource) { resource.Unbind(); });
    }

    template <typename T>
    static const Handle<T> FindByName(const char* pathToFile, const bool strict, const ResourcePool<T>& pool)
    {
        Handle<T> handle = pool.Find([pathToFile](const T& resource) { return resource.GetSourceFile() == pathToFile; });

        if (!handle && !strict)
            handle = pool.Find([pathToFile](const T& resource) { return resource.GetSourceFile().find(pathToFile) != std::string::npos; });

        return handle;
    }
};

ResourceManager::ResourceManager()
    : m_pPools(new ResourcePools)
{

}

ResourceManager::~ResourceManager()
{
    // Resources should already be released by the time
    // we get here, but just as a precaution, check if
    // there is anything that should be released
    if (GetVertexFormatCount() ||
        GetIndexBufferCount() ||
        GetVertexBufferCount() ||
        GetShaderInputCount() ||
        GetShaderProgramCount() ||
        GetTextureCount() ||
        GetRenderTargetCount() ||
        GetModelCount())
        ReleaseAll();

    delete m_pPools;
}

void ResourceManager::ReleaseAll()
{
    UnbindAll();

    ResourcePools::ReleaseAll(m_pPools->tModels);
    ResourcePools::ReleaseAll(m_pPools->tVertexBuffers);
    ResourcePools::ReleaseAll(m_pPools->tIndexBuffers);
    ResourcePools::ReleaseAll(m_pPools->tVertexFormats);
    ResourcePools::ReleaseAll(m_pPools->tShaderInputs);
    ResourcePools::ReleaseAll(m_pPools->tShaderPrograms);
    ResourcePools::ReleaseAll(m_pPools->tRenderTargets);
    ResourcePools::ReleaseAll(m_pPools->tTextures);
}

void ResourceManager::BindAll()
{
    ResourcePools::BindAll(m_pPools->tVertexFormats);
    ResourcePools::BindAll(m_pPools->tIndexBuffers);
    ResourcePools::BindAll(m_pPools->tVertexBuffers);
    //ResourcePools::BindAll(m_pPools->tShaderPrograms);
    ResourcePools::BindAll(m_pPools->tTextures);
    ResourcePools::BindAll(m_pPools->tRenderTargets);
}

void ResourceManager::UnbindAll()
{
    ResourcePools::UnbindAll(m_pPools->tVertexFormats);
    ResourcePools::UnbindAll(m_pPools->tIndexBuffers);
    ResourcePools::UnbindAll(m_pPools->tVertexBuffers);
    //ResourcePools::UnbindAll(m_pPools->tShaderPrograms);
    ResourcePools::UnbindAll(m_pPools->tTextures);
    ResourcePools::UnbindAll(m_pPools->tRenderTargets);

    if(Renderer::GetInstance()->GetProfiler())
        Renderer::GetInstance()->GetProfiler()->ReleaseGPUProfileMarkerResults();
}

const Handle<ShaderInput> ResourceManager::CreateShaderInput(ShaderProgram* const shaderProgram)
{
    ShaderInput* const shdIn = new ShaderInput(shaderProgram);
    return AddShaderInput(shdIn);
}

const Handle<Texture> ResourceManager::CreateTexture(const char* pathToFile)
{
    Handle<Texture> texHandle;
    std::ifstream texFile;
    texFile.open(pathToFile, std::ios::binary);

    if (texFile.is_open())
    {
        char fileSignature[S3D_TEXTURE_FILE_HEADER_SIZE];
        texFile.read(fileSignature, S3D_TEXTURE_FILE_HEADER_SIZE);

        if (memcmp(S3D_TEXTURE_FILE_HEADER, fileSignature, S3D_TEXTURE_FILE_HEADER_SIZE) == 0)
        {
            unsigned int fileVersion = 0;
            texFile.read((char*)&fileVersion, sizeof(unsigned int));

            if (fileVersion == S3D_TEXTURE_FILE_VERSION)
            {
                unsigned int compressedBufferSize = 0, decompressedBufferSize = 0;
                texFile.read((char*)&compressedBufferSize, sizeof(unsigned int));
                texFile.read((char*)&decompressedBufferSize, sizeof(unsigned int));

                S3D_DBGPRINT("Info: Loading texture %s (compressed size: %.3f KB, decompressed size: %.3f KB, %.2f%% compression ratio)\n",
                    pathToFile, (float)compressedBufferSize / 1024.f, (float)decompressedBufferSize / 1024.f,
                    (float)compressedBufferSize / (float)decompressedBufferSize * 100.f);

                if (compressedBufferSize > 0 && compressedBufferSize <= LZ4_COMPRESSBOUND(LZ4_MAX_INPUT_SIZE) &&
                    decompressedBufferSize > 0 && decompressedBufferSize <= LZ4_MAX_INPUT_SIZE)
                {
                    char* const compressedBuffer = new char[compressedBufferSize];
                    char* const decompressedBuffer = new char[decompressedBufferSize];
                    texFile.read(compressedBuffer, compressedBufferSize);
                    const int readBytes = LZ4_decompress_fast(compressedBuffer, decompressedBuffer, decompressedBufferSize);

                    if (readBytes == compressedBufferSize)
                    {
                        imemstream  texBuffer(decompressedBuffer, decompressedBufferSize);
                        texHandle = CreateTexture(PF_NONE, TT_1D, 0, 0, 0, 0, BU_NONE);
                        GetTexture(texHandle)->m_szSourceFile = pathToFile;
                        texBuffer >> *GetTexture(texHandle);
                    }
                    else
                    {
                        S3D_DBGPRINT("Error: Texture %s could not be decompressed", pathToFile);
                        assert(0);
                    }

                    delete[] compressedBuffer;
                    delete[] decompressedBuffer;
                }
                else
                {
                    S3D_DBGPRINT("Error: Texture %s has invalid data size", pathToFile);
                    assert(0);
                }
            }
            else
            {
                S3D_DBGPRINT("Error: Texture %s is version %u but version %u was expected", pathToFile, fileVersion, S3D_TEXTURE_FILE_VERSION);
                assert(0);
            }
        }
        else
        {
            S3D_DBGPRINT("Error: File %s is not a Synesthesia3D texture file", pathToFile);
            assert(0);
        }

        texFile.close();
    }

    return texHandle;
}

const Handle<Model> ResourceManager::CreateModel(const char* pathToFile)
{
    Handle<Model> modelHandle;
    std::ifstream modelFile;
    modelFile.open(pathToFile, std::ios::binary);

    if (modelFile.is_open())
    {
        char fileSignature[S3D_MODEL_FILE_HEADER_SIZE];
        modelFile.read(fileSignature, S3D_MODEL_FILE_HEADER_SIZE);

        if (memcmp(S3D_MODEL_FILE_HEADER, fileSignature, S3D_MODEL_FILE_HEADER_SIZE) == 0)
        {
            unsigned int fileVersion = 0;
            modelFile.read((char*)&fileVersion, sizeof(unsigned int));

            if (fileVersion == S3D_MODEL_FILE_VERSION)
            {
                unsigned int compressedBufferSize = 0, decompressedBufferSize = 0;
                modelFile.read((char*)&compressedBufferSize, sizeof(unsigned int));
                modelFile.read((char*)&decompressedBufferSize, sizeof(unsigned int));

                S3D_DBGPRINT("Info: Loading model %s (compressed size: %.3f KB, decompressed size: %.3f KB, %.2f%% compression ratio)\n",
                    pathToFile, (float)compressedBufferSize / 1024.f, (float)decompressedBufferSize / 1024.f,
                    (float)compressedBufferSize / (float)decompressedBufferSize * 100.f);

                if (compressedBufferSize > 0 && compressedBufferSize <= LZ4_COMPRESSBOUND(LZ4_MAX_INPUT_SIZE) &&
                    decompressedBufferSize > 0 && decompressedBufferSize <= LZ4_MAX_INPUT_SIZE)
                {
                    char* const compressedBuffer = new char[compressedBufferSize];
                    char* const decompressedBuffer = new char[decompressedBufferSize];
                    modelFile.read(compressedBuffer, compressedBufferSize);
                    const int readBytes = LZ4_decompress_fast(compressedBuffer, decompressedBuffer, decompressedBufferSize);

                    if (readBytes == compressedBufferSize)
                    {
                        imemstream  modelBuffer(decompressedBuffer, decompressedBufferSize);
                        Model* const mdl = new Model;
                        mdl->szSourceFile = pathToFile;
                        modelHandle = AddModel(mdl);
                        modelBuffer >> *mdl;
                    }
                    else
                    {
                        S3D_DBGPRINT("Error: Model %s could not be decompressed", pathToFile);
                        assert(0);
                    }

                    delete[] compressedBuffer;
                    delete[] decompressedBuffer;
                }
                else
                {
                    S3D_DBGPRINT("Error: Model %s has invalid data size", pathToFile);
                    assert(0);
                }
            }
            else
            {
                S3D_DBGPRINT("Error: Model %s is version %u but version %u was expected", pathToFile, fileVersion, S3D_MODEL_FILE_VERSION);
                assert(0);
            }
        }
        else
        {
            S3D_DBGPRINT("Error: File %s is not a Synesthesia3D model file", pathToFile);
            assert(0);
        }

        modelFile.close();
    }

    return modelHandle;
}

const Handle<Texture> ResourceManager::FindTexture(const char * pathToFile, const bool strict)
{
    return ResourcePools::FindByName(pathToFile, strict, m_pPools->tTextures);
}

const Handle<Model> ResourceManager::FindModel(const char * pathToFile, const bool strict)
{
    return ResourcePools::FindByName(pathToFile, strict, m_pPools->tModels);
}

VertexFormat* const ResourceManager::GetVertexFormat(const Handle<VertexFormat> handle) const
{
    return m_pPools->tVertexFormats.Get(handle);
}

IndexBuffer* const ResourceManager::GetIndexBuffer(const Handle<IndexBuffer> handle) const
{
    return m_pPools->tIndexBuffers.Get(handle);
}

VertexBuffer* const ResourceManager::GetVertexBuffer(const Handle<VertexBuffer> handle) const
{
    return m_pPools->tVertexBuffers.Get(handle);
}

ShaderInput* const ResourceManager::GetShaderInput(const Handle<ShaderInput> handle) const
{
    return m_pPools->tShaderInputs.Get(handle);
}

ShaderProgram* const ResourceManager::GetShaderProgram(const Handle<ShaderProgram> handle) const
{
    return m_pPools->tShaderPrograms.Get(handle);
}

Texture* const ResourceManager::GetTexture(const Handle<Texture> handle) const
{
    return m_pPools->tTextures.Get(handle);
}

RenderTarget* const ResourceManager::GetRenderTarget(const Handle<RenderTarget> handle) const
{
    return m_pPools->tRenderTargets.Get(handle);
}

Model* const ResourceManager::GetModel(const Handle<Model> handle) const
{
    return m_pPools->tModels.Get(handle);
}

const unsigned int ResourceManager::GetVertexFormatCount() const
{
    return m_pPools->tVertexFormats.GetCount();
}

const unsigned int ResourceManager::GetIndexBufferCount() const
{
    return m_pPools->tIndexBuffers.GetCount();
}

const unsigned int ResourceManager::GetVertexBufferCount() const
{
    return m_pPools->tVertexBuffers.GetCount();
}

const unsigned int ResourceManager::GetShaderInputCount() const
{
    return m_pPools->tShaderInputs.GetCount();
}

const unsigned int ResourceManager::GetShaderProgramCount() const
{
    return m_pPools->tShaderPrograms.GetCount();
}

const unsigned int ResourceManager::GetTextureCount() const
{
    return m_pPools->tTextures.GetCount();
}

const unsigned int ResourceManager::GetRenderTargetCount() const
{
    return m_pPools->tRenderTargets.GetCount();
}

const unsigned int ResourceManager::GetModelCount() const
{
    return m_pPools->tModels.GetCount();
}

void ResourceManager::ReleaseVertexFormat(const Handle<VertexFormat>& handle)
{
    ResourcePools::Release(handle, m_pPools->tVertexFormats);
}

void ResourceManager::ReleaseVertexFormat(Handle<VertexFormat>& handle)
{
    ResourcePools::Release(handle, m_pPools->tVertexFormats);
}

void ResourceManager::ReleaseIndexBuffer(const Handle<IndexBuffer>& handle)
{
    ResourcePools::Release(handle, m_pPools->tIndexBuffers);
}

void ResourceManager::ReleaseIndexBuffer(Handle<IndexBuffer>& handle)
{
    ResourcePools::Release(handle, m_pPools->tIndexBuffers);
}

void ResourceManager::ReleaseVertexBuffer(const Handle<VertexBuffer>& handle)
{
    ResourcePools::Release(handle, m_pPools->tVertexBuffers);
}

void ResourceManager::ReleaseVertexBuffer(Handle<VertexBuffer>& handle)
{
    ResourcePools::Release(handle, m_pPools->tVertexBuffers);
}

void ResourceManager::ReleaseShaderInput(const Handle<ShaderInput>& handle)
{
    ResourcePools::Release(handle, m_pPools->tShaderInputs);
}

void ResourceManager::ReleaseShaderInput(Handle<ShaderInput>& handle)
{
    ResourcePools::Release(handle, m_pPools->tShaderInputs);
}

void ResourceManager::ReleaseShaderProgram(const Handle<ShaderProgram>& handle)
{
    ResourcePools::Release(handle, m_pPools->tShaderPrograms);
}

void ResourceManager::ReleaseShaderProgram(Handle<ShaderProgram>& handle)
{
    ResourcePools::Release(handle, m_pPools->tShaderPrograms);
}

void ResourceManager::ReleaseTexture(const Handle<Texture>& handle)
{
    ResourcePools::Release(handle, m_pPools->tTextures);
}

void ResourceManager::ReleaseTexture(Handle<Texture>& handle)
{
    ResourcePools::Release(handle, m_pPools->tTextures);
}

void ResourceManager::ReleaseRenderTarget(const Handle<RenderTarget>& handle)
{
    ResourcePools::Release(handle, m_pPools->tRenderTargets);
}

void ResourceManager::ReleaseRenderTarget(Handle<RenderTarget>& handle)
{
    ResourcePools::Release(handle, m_pPools->tRenderTargets);
}

void ResourceManager::ReleaseModel(const Handle<Model>& handle)
{
    ResourcePools::Release(handle, m_pPools->tModels);
}

void ResourceManager::ReleaseModel(Handle<Model>& handle)
{
    ResourcePools::Release(handle, m_pPools->tModels);
}

const Handle<VertexFormat> ResourceManager::AddVertexFormat(VertexFormat* vf)
{
    return ResourcePools::Add(vf, m_pPools->tVertexFormats);
}

const Handle<IndexBuffer> ResourceManager::AddIndexBuffer(IndexBuffer* ib)
{
    return ResourcePools::Add(ib, m_pPools->tIndexBuffers);
}

const Handle<VertexBuffer> ResourceManager::AddVertexBuffer(VertexBuffer* vb)
{
    return ResourcePools::Add(vb, m_pPools->tVertexBuffers);
}

const Handle<ShaderProgram> ResourceManager::AddShaderProgram(ShaderProgram* shdProg)
{
    return ResourcePools::Add(shdProg, m_pPools->tShaderPrograms);
}

const Handle<Texture> ResourceManager::AddTexture(Texture* tex)
{
    return ResourcePools::Add(tex, m_pPools->tTextures);
}

const Handle<RenderTarget> ResourceManager::AddRenderTarget(RenderTarget* rt)
{
    return ResourcePools::Add(rt, m_pPools->tRenderTargets);
}

const Handle<ShaderInput> ResourceManager::AddShaderInput(ShaderInput* shdIn)
{
    return ResourcePools::Add(shdIn, m_pPools->tShaderInputs);
}

const Handle<Model> ResourceManager::AddModel(Model* mdl)
{
    return ResourcePools::Add(mdl, m_pPools->tModels);
}
