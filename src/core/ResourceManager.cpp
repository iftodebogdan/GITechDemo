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

ResourceManager::ResourceManager()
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
}

template <typename T>
static void ResourceManager::ReleaseResources(ResourcePool<T>& pool)
{
    for (T* const resource : pool.RemoveAll())
        delete resource;
}

void ResourceManager::ReleaseAll()
{
    UnbindAll();

    ReleaseResources(m_tModels);
    ReleaseResources(m_tVertexFormats);
    ReleaseResources(m_tIndexBuffers);
    ReleaseResources(m_tVertexBuffers);
    ReleaseResources(m_tShaderInputs);
    ReleaseResources(m_tShaderPrograms);
    ReleaseResources(m_tRenderTargets);
    ReleaseResources(m_tTextures);
}

template <typename T>
static void ResourceManager::BindResources(const ResourcePool<T>& pool)
{
    pool.ForEach([](T& resource) { resource.Bind(); });
}

void ResourceManager::BindAll()
{
    BindResources(m_tVertexFormats);
    BindResources(m_tIndexBuffers);
    BindResources(m_tVertexBuffers);
    //BindResources(m_tShaderPrograms);
    BindResources(m_tTextures);
    BindResources(m_tRenderTargets);
}

template <typename T>
static void ResourceManager::UnbindResources(const ResourcePool<T>& pool)
{
    pool.ForEach([](T& resource) { resource.Unbind(); });
}

void ResourceManager::UnbindAll()
{
    UnbindResources(m_tVertexFormats);
    UnbindResources(m_tIndexBuffers);
    UnbindResources(m_tVertexBuffers);
    //UnbindResources(m_tShaderPrograms);
    UnbindResources(m_tTextures);
    UnbindResources(m_tRenderTargets);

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

template <typename T>
static const Handle<T> ResourceManager::FindByName(const char* pathToFile, const bool strict, const ResourcePool<T>& pool)
{
    Handle<T> handle = pool.Find([pathToFile](const T& resource) { return resource.GetSourceFile() == pathToFile; });

    if (!handle && !strict)
        handle = pool.Find([pathToFile](const T& resource) { return resource.GetSourceFile().find(pathToFile) != std::string::npos; });

    return handle;
}

const Handle<Texture> ResourceManager::FindTexture(const char * pathToFile, const bool strict)
{
    return FindByName(pathToFile, strict, m_tTextures);
}

const Handle<Model> ResourceManager::FindModel(const char * pathToFile, const bool strict)
{
    return FindByName(pathToFile, strict, m_tModels);
}

VertexFormat* const ResourceManager::GetVertexFormat(const Handle<VertexFormat> handle) const
{
    return m_tVertexFormats.Get(handle);
}

IndexBuffer* const ResourceManager::GetIndexBuffer(const Handle<IndexBuffer> handle) const
{
    return m_tIndexBuffers.Get(handle);
}

VertexBuffer* const ResourceManager::GetVertexBuffer(const Handle<VertexBuffer> handle) const
{
    return m_tVertexBuffers.Get(handle);
}

ShaderInput* const ResourceManager::GetShaderInput(const Handle<ShaderInput> handle) const
{
    return m_tShaderInputs.Get(handle);
}

ShaderProgram* const ResourceManager::GetShaderProgram(const Handle<ShaderProgram> handle) const
{
    return m_tShaderPrograms.Get(handle);
}

Texture* const ResourceManager::GetTexture(const Handle<Texture> handle) const
{
    return m_tTextures.Get(handle);
}

RenderTarget* const ResourceManager::GetRenderTarget(const Handle<RenderTarget> handle) const
{
    return m_tRenderTargets.Get(handle);
}

Model* const ResourceManager::GetModel(const Handle<Model> handle) const
{
    return m_tModels.Get(handle);
}

const unsigned int ResourceManager::GetVertexFormatCount() const
{
    return m_tVertexFormats.GetCount();
}

const unsigned int ResourceManager::GetIndexBufferCount() const
{
    return m_tIndexBuffers.GetCount();
}

const unsigned int ResourceManager::GetVertexBufferCount() const
{
    return m_tVertexBuffers.GetCount();
}

const unsigned int ResourceManager::GetShaderInputCount() const
{
    return m_tShaderInputs.GetCount();
}

const unsigned int ResourceManager::GetShaderProgramCount() const
{
    return m_tShaderPrograms.GetCount();
}

const unsigned int ResourceManager::GetTextureCount() const
{
    return m_tTextures.GetCount();
}

const unsigned int ResourceManager::GetRenderTargetCount() const
{
    return m_tRenderTargets.GetCount();
}

const unsigned int ResourceManager::GetModelCount() const
{
    return m_tModels.GetCount();
}

template <typename T>
static void ResourceManager::ReleaseResource(const Handle<T>& handle, ResourcePool<T>& pool)
{
    T* const resource = pool.Remove(handle);
    assert(resource || !handle); // Was this resource already released?
    delete resource;
}

template <typename T>
static void ResourceManager::ReleaseResource(Handle<T>& handle, ResourcePool<T>& pool)
{
    const Handle<T> released = handle;
    handle = NullHandle;
    ReleaseResource(released, pool);
}

void ResourceManager::ReleaseVertexFormat(const Handle<VertexFormat>& handle)
{
    ReleaseResource(handle, m_tVertexFormats);
}

void ResourceManager::ReleaseVertexFormat(Handle<VertexFormat>& handle)
{
    ReleaseResource(handle, m_tVertexFormats);
}

void ResourceManager::ReleaseIndexBuffer(const Handle<IndexBuffer>& handle)
{
    ReleaseResource(handle, m_tIndexBuffers);
}

void ResourceManager::ReleaseIndexBuffer(Handle<IndexBuffer>& handle)
{
    ReleaseResource(handle, m_tIndexBuffers);
}

void ResourceManager::ReleaseVertexBuffer(const Handle<VertexBuffer>& handle)
{
    ReleaseResource(handle, m_tVertexBuffers);
}

void ResourceManager::ReleaseVertexBuffer(Handle<VertexBuffer>& handle)
{
    ReleaseResource(handle, m_tVertexBuffers);
}

void ResourceManager::ReleaseShaderInput(const Handle<ShaderInput>& handle)
{
    ReleaseResource(handle, m_tShaderInputs);
}

void ResourceManager::ReleaseShaderInput(Handle<ShaderInput>& handle)
{
    ReleaseResource(handle, m_tShaderInputs);
}

void ResourceManager::ReleaseShaderProgram(const Handle<ShaderProgram>& handle)
{
    ReleaseResource(handle, m_tShaderPrograms);
}

void ResourceManager::ReleaseShaderProgram(Handle<ShaderProgram>& handle)
{
    ReleaseResource(handle, m_tShaderPrograms);
}

void ResourceManager::ReleaseTexture(const Handle<Texture>& handle)
{
    ReleaseResource(handle, m_tTextures);
}

void ResourceManager::ReleaseTexture(Handle<Texture>& handle)
{
    ReleaseResource(handle, m_tTextures);
}

void ResourceManager::ReleaseRenderTarget(const Handle<RenderTarget>& handle)
{
    ReleaseResource(handle, m_tRenderTargets);
}

void ResourceManager::ReleaseRenderTarget(Handle<RenderTarget>& handle)
{
    ReleaseResource(handle, m_tRenderTargets);
}

void ResourceManager::ReleaseModel(const Handle<Model>& handle)
{
    ReleaseResource(handle, m_tModels);
}

void ResourceManager::ReleaseModel(Handle<Model>& handle)
{
    ReleaseResource(handle, m_tModels);
}

template <typename T>
static const Handle<T> ResourceManager::AddResource(T* const resource, ResourcePool<T>& pool)
{
    const Handle<T> handle = pool.Add(resource);
    if (!handle)
        delete resource;

    return handle;
}

const Handle<VertexFormat> ResourceManager::AddVertexFormat(VertexFormat* vf)
{
    return AddResource(vf, m_tVertexFormats);
}

const Handle<IndexBuffer> ResourceManager::AddIndexBuffer(IndexBuffer* ib)
{
    return AddResource(ib, m_tIndexBuffers);
}

const Handle<VertexBuffer> ResourceManager::AddVertexBuffer(VertexBuffer* vb)
{
    return AddResource(vb, m_tVertexBuffers);
}

const Handle<ShaderProgram> ResourceManager::AddShaderProgram(ShaderProgram* shdProg)
{
    return AddResource(shdProg, m_tShaderPrograms);
}

const Handle<Texture> ResourceManager::AddTexture(Texture* tex)
{
    return AddResource(tex, m_tTextures);
}

const Handle<RenderTarget> ResourceManager::AddRenderTarget(RenderTarget* rt)
{
    return AddResource(rt, m_tRenderTargets);
}

const Handle<ShaderInput> ResourceManager::AddShaderInput(ShaderInput* shdIn)
{
    return AddResource(shdIn, m_tShaderInputs);
}

const Handle<Model> ResourceManager::AddModel(Model* mdl)
{
    return AddResource(mdl, m_tModels);
}
