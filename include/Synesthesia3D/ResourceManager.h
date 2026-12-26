#pragma once

#include <Synesthesia3D/ResourceData.h>
#include <Synesthesia3D/Handle.h>
#include <Synesthesia3D/utils/ResourcePool.h>

namespace Synesthesia3D
{
    class VertexFormat;
    class VertexBuffer;
    class IndexBuffer;
    class Texture;
    class ShaderProgram;
    class ShaderProgram;
    class ShaderInput;
    class RenderTarget;

    /**
     * @brief   Manages all allocated resources.
     */
    class ResourceManager
    {

    public:

        /**
         * @brief   Destroys all resources.
         */
                SYNESTHESIA3D_DLL   void    ReleaseAll();

        /**
         * @brief   Creates all platform specific resources.
         *
         * @note    Not of much interest to the average user. Mainly used in the device reset mechanic.
         */
                SYNESTHESIA3D_DLL   void    BindAll();

        /**
         * @brief   Destroys all platform specific resources.
         *
         * @note    Not of much interest to the average user. Mainly used in the device reset mechanic.
         */
        virtual SYNESTHESIA3D_DLL   void    UnbindAll();

        /**
         * @brief   Describes a vertex format.
         * @note    Support for deferred creation of a vertex format.
         *
         * @param[in]   attributeCount  The number of vertex format attributes.
         *
         * @return  Handle of the created resource.
         *
         * @see     VertexFormat
         */
        virtual SYNESTHESIA3D_DLL   const Handle<VertexFormat>  CreateVertexFormat(const unsigned int attributeCount) PURE_VIRTUAL;

        /**
         * @brief   Describes a vertex format.
         *
         * @param[in]   attributeCount  The number of vertex format attributes.
         * @param[in]   semantic        Vertex semantic.
         * @param[in]   type            Data type.
         * @param[in]   semanticIdx     Semantic index.
         * @param[in]   ...             attributeCount - 1 pairs of semantic and semanticIdx.
         *
         * @return  Handle of the created resource.
         *
         * @see     VertexFormat
         */
        virtual SYNESTHESIA3D_DLL   const Handle<VertexFormat>  CreateVertexFormat(const unsigned int attributeCount, const VertexAttributeSemantic semantic, const VertexAttributeType type, const unsigned int semanticIdx, ...) PURE_VIRTUAL;

        /**
         * @brief   Creates an index buffer.
         *
         * @param[in]   indexCount      Number of indices.
         * @param[in]   indexFormat     Bit size of an index.
         * @param[in]   usage           Memory access type for buffer.
         *
         * @return  Handle of the created resource.
         *
         * @see IndexBuffer
         */
        virtual SYNESTHESIA3D_DLL   const Handle<IndexBuffer>   CreateIndexBuffer(const unsigned int indexCount, const IndexBufferFormat indexFormat = IBF_INDEX16, const BufferUsage usage = BU_STATIC) PURE_VIRTUAL;

        /**
         * @brief   Creates a vertex buffer.
         *
         * @param[in]   vertexFormat    Format of the vertex buffer.
         * @param[in]   vertexCount     Number of vertices.
         * @param[in]   indexBuffer     Optional index buffer.
         * @param[in]   usage           Memory access type for buffer.
         *
         * @return  Handle of the created resource.
         *
         * @see     VertexBuffer
         */
        virtual SYNESTHESIA3D_DLL   const Handle<VertexBuffer>  CreateVertexBuffer(VertexFormat* const vertexFormat, const unsigned int vertexCount, IndexBuffer* const indexBuffer = nullptr, const BufferUsage usage = BU_STATIC) PURE_VIRTUAL;

        /**
         * @brief   Creates a shader input object which allows for configuring shader constants.
         *
         * @param[in]   shaderProgram       Shader binary object used for describing shader inputs.
         *
         * @return  Handle of the created resource.
         *
         * @see     ShaderInput
         */
                SYNESTHESIA3D_DLL   const Handle<ShaderInput>   CreateShaderInput(ShaderProgram* const shaderProgram);

        /**
         * @brief   Creates a shader program.
         *
         * @param[in]   filePath        Path to shader file.
         * @param[in]   programType     Shader stage.
         * @param[in]   entryPoint      Optional entry function name.
         *
         * @return  Handle of the created resource.
         *
         * @see     ShaderProgram
         */
        virtual SYNESTHESIA3D_DLL   const Handle<ShaderProgram> CreateShaderProgram(const char* filePath, const ShaderProgramType programType, const char* entryPoint = "") PURE_VIRTUAL;

        /**
         * @brief   Creates a texture.
         *
         * @param[in]   pixelFormat     Pixel bit depth.
         * @param[in]   texType         Type of texture (2D/cube/etc.).
         * @param[in]   sizeX           Width of texture.
         * @param[in]   sizeY           Height of texture.
         * @param[in]   sizeZ           Depth of texture.
         * @param[in]   mipCount        Number of mips (0 for max).
         * @param[in]   usage           Memory access type.
         *
         * @return  Handle of the created resource.
         *
         * @see     Texture
         */
        virtual SYNESTHESIA3D_DLL   const Handle<Texture>       CreateTexture(const PixelFormat pixelFormat, const TextureType texType, const unsigned int sizeX, const unsigned int sizeY = 1, const unsigned int sizeZ = 1, const unsigned int mipCount = 0, const BufferUsage usage = BU_TEXTURE) PURE_VIRTUAL;

        /**
         * @brief   Creates a texture and load data from an image file.
         *
         * @param[in]   pathToFile  Path to texture file (*.s3dtex)
         *
         * @return  Handle of the created resource.
         *
         * @see     Texture
         */
                SYNESTHESIA3D_DLL   const Handle<Texture>       CreateTexture(const char* pathToFile);

        /**
         * @brief   Creates a render target.
         *
         * @param[in]   targetCount         Number of color render targets.
         * @param[in]   pixelFormat         Pixel format of color render targets.
         * @param[in]   width               Width of render target.
         * @param[in]   height              Height of render target.
         * @param[in]   hasMipmaps          Automatic generation of mips.
         * @param[in]   hasDepthStencil     Has depth target.
         * @param[in]   depthStencilFormat  Pixel format of depth target.
         *
         * @return  Handle of the created resource.
         *
         * @see     RenderTarget
         */
        virtual SYNESTHESIA3D_DLL   const Handle<RenderTarget>  CreateRenderTarget(const unsigned int targetCount, PixelFormat pixelFormat, const unsigned int width, const unsigned int height, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat) PURE_VIRTUAL;

        /**
         * @brief   Creates a render target.
         *
         * @note        The widthRatio and heightRatio parameters are relative
         *          to the backbuffer's resolution, for dynamic render target sizes.
         *
         * @param[in]   targetCount         Number of color targets.
         * @param[in]   pixelFormat         Pixel format of color render targets.
         * @param[in]   widthRatio          Width ratio relative to back buffer size.
         * @param[in]   heightRatio         Height ratio relative to back buffer size.
         * @param[in]   hasMipmaps          Automatic generation of mips.
         * @param[in]   hasDepthStencil     Has depth target.
         * @param[in]   depthStencilFormat  Pixel format of depth target.
         *
         * @return  Handle of the created resource.
         *
         * @see     RenderTarget
         */
        virtual SYNESTHESIA3D_DLL   const Handle<RenderTarget>  CreateRenderTarget(const unsigned int targetCount, PixelFormat pixelFormat, const float widthRatio, const float heightRatio, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat) PURE_VIRTUAL;

        /**
         * @brief   Creates a render target.
         *
         * @param[in]   targetCount         Number of color targets.
         * @param[in]   pixelFormatRT0      Pixel format of first render target.
         * @param[in]   pixelFormatRT1      Pixel format of second render target, if applicable.
         * @param[in]   pixelFormatRT2      Pixel format of third render target, if applicable.
         * @param[in]   pixelFormatRT3      Pixel format of fourth render target, if applicable.
         * @param[in]   width               Width of render target.
         * @param[in]   height              Height of render target.
         * @param[in]   hasMipmaps          Automatic generation of mips.
         * @param[in]   hasDepthStencil     Has depth target.
         * @param[in]   depthStencilFormat  Pixel format of depth target.
         *
         * @return  Handle of the created resource.
         *
         * @see     RenderTarget
         */
        virtual SYNESTHESIA3D_DLL   const Handle<RenderTarget>  CreateRenderTarget(const unsigned int targetCount, PixelFormat pixelFormatRT0, PixelFormat pixelFormatRT1, PixelFormat pixelFormatRT2, PixelFormat pixelFormatRT3, const unsigned int width, const unsigned int height, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat) PURE_VIRTUAL;

        /**
         * @brief   Creates a render target.
         *
         * @note        The widthRatio and heightRatio parameters are relative
         *          to the backbuffer's resolution, for dynamic render target sizes.
         *
         * @param[in]   targetCount         Number of color targets.
         * @param[in]   pixelFormatRT0      Pixel format of first render target.
         * @param[in]   pixelFormatRT1      Pixel format of second render target, if applicable.
         * @param[in]   pixelFormatRT2      Pixel format of third render target, if applicable.
         * @param[in]   pixelFormatRT3      Pixel format of fourth render target, if applicable.
         * @param[in]   widthRatio          Width of render target.
         * @param[in]   heightRatio         Height of render target.
         * @param[in]   hasMipmaps          Automatic generation of mips.
         * @param[in]   hasDepthStencil     Has depth target.
         * @param[in]   depthStencilFormat  Pixel format of depth target.
         *
         * @return  Handle of the created resource.
         *
         * @see     RenderTarget
         */
        virtual SYNESTHESIA3D_DLL   const Handle<RenderTarget>  CreateRenderTarget(const unsigned int targetCount, PixelFormat pixelFormatRT0, PixelFormat pixelFormatRT1, PixelFormat pixelFormatRT2, PixelFormat pixelFormatRT3, const float widthRatio, const float heightRatio, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat) PURE_VIRTUAL;

        /**
         * @brief   Loads a model file.
         *
         * @param[in]   pathToFile  Path to model file (*.s3dmdl).
         *
         * @return  Handle of the created resource.
         *
         * @see Model
         */
                SYNESTHESIA3D_DLL   const Handle<Model>         CreateModel(const char* pathToFile);

        /**
         * @brief   Gets a vertex format.
         *
         * @param[in]   handle  Handle of the resource.
         *
         * @return  Vertex format object the handle refers to, or nullptr if the handle is empty or stale.
         *
         * @see CreateVertexFormat()
         */
                SYNESTHESIA3D_DLL VertexFormat*     const   GetVertexFormat(const Handle<VertexFormat> handle)   const;
                
        /**
         * @brief   Gets a index buffer.
         *
         * @param[in]   handle  Handle of the resource.
         *
         * @return  Index buffer object the handle refers to, or nullptr if the handle is empty or stale.
         *
         * @see CreateIndexBuffer()
         */
                SYNESTHESIA3D_DLL IndexBuffer*      const   GetIndexBuffer(const Handle<IndexBuffer> handle)     const;
                
        /**
         * @brief   Gets a vertex buffer.
         *
         * @param[in]   handle  Handle of the resource.
         *
         * @return  Vertex buffer object the handle refers to, or nullptr if the handle is empty or stale.
         *
         * @see CreateVertexBuffer()
         */
                SYNESTHESIA3D_DLL VertexBuffer*     const   GetVertexBuffer(const Handle<VertexBuffer> handle)   const;

        /**
         * @brief   Gets a shader input.
         *
         * @param[in]   handle  Handle of the resource.
         *
         * @return  Shader input object the handle refers to, or nullptr if the handle is empty or stale.
         *
         * @see CreateShaderInput()
         */
                SYNESTHESIA3D_DLL ShaderInput*      const   GetShaderInput(const Handle<ShaderInput> handle)     const;

        /**
         * @brief   Gets a shader program.
         *
         * @param[in]   handle  Handle of the resource.
         *
         * @return  Shader program object the handle refers to, or nullptr if the handle is empty or stale.
         *
         * @see CreateShaderProgram()
         */
                SYNESTHESIA3D_DLL ShaderProgram*    const   GetShaderProgram(const Handle<ShaderProgram> handle) const;

        /**
         * @brief   Gets a texture.
         *
         * @param[in]   handle  Handle of the resource.
         *
         * @return  Texture object the handle refers to, or nullptr if the handle is empty or stale.
         *
         * @see CreateTexture()
         */
                SYNESTHESIA3D_DLL Texture*          const   GetTexture(const Handle<Texture> handle)             const;
                
        /**
         * @brief   Gets a render target.
         *
         * @param[in]   handle  Handle of the resource.
         *
         * @return  Render target object the handle refers to, or nullptr if the handle is empty or stale.
         *
         * @see CreateRenderTarget()
         */
                SYNESTHESIA3D_DLL RenderTarget*     const   GetRenderTarget(const Handle<RenderTarget> handle)   const;
                
        /**
         * @brief   Gets a model.
         *
         * @param[in]   handle  Handle of the resource.
         *
         * @return  Model object the handle refers to, or nullptr if the handle is empty or stale.
         *
         * @see CreateModel()
         */
                SYNESTHESIA3D_DLL Model*            const   GetModel(const Handle<Model> handle)                 const;
                
        /**
         * @brief   Gets the number of vertex formats.
         *
         * @return  The number of vertex format objects.
         *
         * @see GetVertexFormat()
         */
                SYNESTHESIA3D_DLL   const unsigned int      GetVertexFormatCount()      const;
                
        /**
         * @brief   Gets the number of index buffers.
         *
         * @return  The number of index buffer objects.
         *
         * @see GetIndexBuffer()
         */
                SYNESTHESIA3D_DLL   const unsigned int      GetIndexBufferCount()       const;
                
        /**
         * @brief   Gets the number of vertex buffers.
         *
         * @return  The number of vertex buffer objects.
         *
         * @see GetVertexBuffer()
         */
                SYNESTHESIA3D_DLL   const unsigned int      GetVertexBufferCount()      const;
                
        /**
         * @brief   Gets the number of shader inputs.
         *
         * @return  The number of shader input objects.
         *
         * @see GetShaderInput()
         */
                SYNESTHESIA3D_DLL   const unsigned int      GetShaderInputCount()       const;
                
        /**
         * @brief   Gets the number of shader program.
         *
         * @return  The number of shader program objects.
         *
         * @see GetShaderProgram()
         */
                SYNESTHESIA3D_DLL   const unsigned int      GetShaderProgramCount()     const;

        /**
         * @brief   Gets the number of texture.
         *
         * @return  The number of texture objects.
         *
         * @see GetTexture()
         */
                SYNESTHESIA3D_DLL   const unsigned int      GetTextureCount()           const;
                
        /**
         * @brief   Gets the number of render targets.
         *
         * @return  The number of render target objects.
         *
         * @see GetRenderTarget()
         */
                SYNESTHESIA3D_DLL   const unsigned int      GetRenderTargetCount()      const;
                
        /**
         * @brief   Gets the number of models.
         *
         * @return  The number of model objects.
         *
         * @see GetModel()
         */
                SYNESTHESIA3D_DLL   const unsigned int      GetModelCount()             const;

        /**
         * @brief   Finds a texture by its original file name from which it was loaded.
         *
         * @note    If the strict parameter is set to false, it will first try to find an exact match, then try
         *          to find a substring in the resource's original file path; default behaviour (i.e. strict = true)
         *          is to only search for an exact match
         *
         * @param[in]   pathToFile  Texture file name.
         * @param[in]   strict      Searching mode.
         *
         * @return  Handle of the texture, or an empty one if there is none.
         */
                SYNESTHESIA3D_DLL   const Handle<Texture>       FindTexture(const char* pathToFile, const bool strict = true);
                
        /**
         * @brief   Finds a model by its original file name from which it was loaded.
         *
         * @note    If the strict parameter is set to false, it will first try to find an exact
         *          match, then try to find a substring in the resource's original file path.
         *          Default behaviour (i.e. strict = true) is to only search for an exact match.
         *
         * @param[in]   pathToFile  Model file name.
         * @param[in]   strict      Searching mode.
         *
         * @return  Handle of the model, or an empty one if there is none.
         */
                SYNESTHESIA3D_DLL   const Handle<Model>         FindModel(const char* pathToFile, const bool strict = true);

        /**
         * @brief   Destroys a vertex format.
         *
         * @param[in]   handle  Handle of the resource. If it is not const, it is set to @ref NullHandle.
         *
         * @see CreateVertexFormat()
         */
                SYNESTHESIA3D_DLL           void            ReleaseVertexFormat(const Handle<VertexFormat>& handle);
                SYNESTHESIA3D_DLL           void            ReleaseVertexFormat(Handle<VertexFormat>& handle);
                
        /**
         * @brief   Destroys an index buffer.
         *
         * @param[in]   handle  Handle of the resource. If it is not const, it is set to @ref NullHandle.
         *
         * @see CreateIndexBuffer()
         */
                SYNESTHESIA3D_DLL           void            ReleaseIndexBuffer(const Handle<IndexBuffer>& handle);
                SYNESTHESIA3D_DLL           void            ReleaseIndexBuffer(Handle<IndexBuffer>& handle);
                
        /**
         * @brief   Destroys a vertex buffer.
         *
         * @param[in]   handle  Handle of the resource. If it is not const, it is set to @ref NullHandle.
         *
         * @see CreateVertexBuffer()
         */
                SYNESTHESIA3D_DLL           void            ReleaseVertexBuffer(const Handle<VertexBuffer>& handle);
                SYNESTHESIA3D_DLL           void            ReleaseVertexBuffer(Handle<VertexBuffer>& handle);
                
        /**
         * @brief   Destroys a shader input.
         *
         * @param[in]   handle  Handle of the resource. If it is not const, it is set to @ref NullHandle.
         *
         * @see CreateShaderInput()
         */
                SYNESTHESIA3D_DLL           void            ReleaseShaderInput(const Handle<ShaderInput>& handle);
                SYNESTHESIA3D_DLL           void            ReleaseShaderInput(Handle<ShaderInput>& handle);
                
        /**
         * @brief   Destroys a shader program.
         *
         * @param[in]   handle  Handle of the resource. If it is not const, it is set to @ref NullHandle.
         *
         * @see CreateShaderProgram()
         */
                SYNESTHESIA3D_DLL           void            ReleaseShaderProgram(const Handle<ShaderProgram>& handle);
                SYNESTHESIA3D_DLL           void            ReleaseShaderProgram(Handle<ShaderProgram>& handle);

        /**
         * @brief   Destroys a texture.
         *
         * @param[in]   handle  Handle of the resource. If it is not const, it is set to @ref NullHandle.
         *
         * @see CreateTexture()
         */
                SYNESTHESIA3D_DLL           void            ReleaseTexture(const Handle<Texture>& handle);
                SYNESTHESIA3D_DLL           void            ReleaseTexture(Handle<Texture>& handle);
                
        /**
         * @brief   Destroys a render target.
         *
         * @param[in]   handle  Handle of the resource. If it is not const, it is set to @ref NullHandle.
         *
         * @see CreateRenderTarget()
         */
                SYNESTHESIA3D_DLL           void            ReleaseRenderTarget(const Handle<RenderTarget>& handle);
                SYNESTHESIA3D_DLL           void            ReleaseRenderTarget(Handle<RenderTarget>& handle);
                
        /**
         * @brief   Destroys a model.
         * @note    Destroying a model will also destroy underlying resource such as vertex buffers,
         *          vertex formats, index buffers and textures.
         *
         * @param[in]   handle  Handle of the resource. If it is not const, it is set to @ref NullHandle.
         *
         * @see CreateModel()
         */
                SYNESTHESIA3D_DLL           void            ReleaseModel(const Handle<Model>& handle);
                SYNESTHESIA3D_DLL           void            ReleaseModel(Handle<Model>& handle);
                
    protected:
        
        /**
         * @brief Constructor.
         *
         * @details Meant to be used only by @ref Renderer::Initialize().
         */
        ResourceManager();
        
        /**
         * @brief Destructor.
         *
         * @details Meant to be used only by @ref Renderer::DestroyInstance().
         */
        virtual ~ResourceManager();

        const Handle<VertexFormat> AddVertexFormat(VertexFormat* vf);         /**< @brief Adds a vertex format to the corresponding pool and returns its handle. */
        const Handle<IndexBuffer> AddIndexBuffer(IndexBuffer* ib);            /**< @brief Adds an index buffer to the corresponding pool and returns its handle. */
        const Handle<VertexBuffer> AddVertexBuffer(VertexBuffer* vb);         /**< @brief Adds a vertex buffer to the corresponding pool and returns its handle. */
        const Handle<ShaderProgram> AddShaderProgram(ShaderProgram* shdProg); /**< @brief Adds a shader program to the corresponding pool and returns its handle. */
        const Handle<Texture> AddTexture(Texture* tex);                       /**< @brief Adds a texture to the corresponding pool and returns its handle. */
        const Handle<RenderTarget> AddRenderTarget(RenderTarget* rt);         /**< @brief Adds a render target to the corresponding pool and returns its handle. */
        const Handle<ShaderInput> AddShaderInput(ShaderInput* shdIn);         /**< @brief Adds a shader input to the corresponding pool and returns its handle. */
        const Handle<Model> AddModel(Model* mdl);                             /**< @brief Adds a model to the corresponding pool and returns its handle. */

        ResourcePool<VertexFormat>      m_tVertexFormats;       /**< @brief The vertex formats created by the resource manager. */
        ResourcePool<IndexBuffer>       m_tIndexBuffers;        /**< @brief The index buffers created by the resource manager. */
        ResourcePool<VertexBuffer>      m_tVertexBuffers;       /**< @brief The vertex buffers created by the resource manager. */
        ResourcePool<ShaderInput>       m_tShaderInputs;        /**< @brief The shader inputs created by the resource manager. */
        ResourcePool<ShaderProgram>     m_tShaderPrograms;      /**< @brief The shader programs created by the resource manager. */
        ResourcePool<Texture>           m_tTextures;            /**< @brief The textures created by the resource manager. */
        ResourcePool<RenderTarget>      m_tRenderTargets;       /**< @brief The render targets created by the resource manager. */
        ResourcePool<Model>             m_tModels;              /**< @brief The models created by the resource manager. */

        friend class Renderer;

    private:
        template <typename T>
        static const Handle<T> AddResource(T* const resource, ResourcePool<T>& pool);

        template <typename T>
        static void ReleaseResource(const Handle<T>& handle, ResourcePool<T>& pool);

        template <typename T>
        static void ReleaseResource(Handle<T>& handle, ResourcePool<T>& pool);

        template <typename T>
        static void ReleaseResources(ResourcePool<T>& pool);

        template <typename T>
        static void BindResources(const ResourcePool<T>& pool);

        template <typename T>
        static void UnbindResources(const ResourcePool<T>& pool);

        template <typename T>
        static const Handle<T> FindByName(const char* pathToFile, const bool strict, const ResourcePool<T>& pool);
    };
}
