#ifndef BUFFER_H
#define BUFFER_H

#include <Synesthesia3D/ResourceData.h>

namespace Synesthesia3D
{
    /**
     * @brief   Base class which manages memory buffers.
     */
    class Buffer
    {

    public:

        /**
         * @brief   Returns the number of elements (vertices, indices, pixels, etc.) in the buffer.
         */
        SYNESTHESIA3D_DLL const unsigned int    GetElementCount() const;

        /**
         * @brief   Returns the size, in bytes, of an element.
         */
        SYNESTHESIA3D_DLL const unsigned int    GetElementSize() const;

        /**
         * @brief   Returns the usage option of the buffer.
         */
        SYNESTHESIA3D_DLL const BufferUsage     GetUsage() const;

        /**
         * @brief   Returns the size, in bytes, of the entire buffer.
         */
        SYNESTHESIA3D_DLL const unsigned int    GetSize() const;

        /**
         * @brief   Returns a pointer to the beginning of the buffer.
         */
        SYNESTHESIA3D_DLL       s3dByte*            GetData() const;

    protected:

        /**
         * @brief   Constructor.
         *
         * @details Meant to be used only by child classes.
         * @see     IndexBuffer
         * @see     ShaderInput
         * @see     Texture
         * @see     VertexBuffer
         *
         * @param[in]   elementCount    The number of elements.
         * @param[in]   elementSize     The size, in bytes, of a single element.
         * @param[in]   usage           How the resource will be used.
         */
        Buffer(const unsigned int elementCount, const unsigned int elementSize, const BufferUsage usage);

        /**
         * @brief   Destructor.
         *
         * @details Meant to be used only by child classes.
         * @see     IndexBuffer
         * @see     ShaderInput
         * @see     Texture
         * @see     VertexBuffer
         */
        virtual ~Buffer();

        unsigned int    m_nElementCount;    /**< @brief Holds the number of elements. */
        unsigned int    m_nElementSize;     /**< @brief Holds the size in bytes of an element. */
        BufferUsage     m_eBufferUsage;     /**< @brief Holds the type of usage of the buffer. */
        unsigned int    m_nSize;            /**< @brief Holds the total size in bytes of the buffer. */
        s3dByte*            m_pData;            /**< @brief Pointer to the beginning of the buffer. */



        friend class ResourceManager;

        /**
         * @brief   Serializes buffer data.
         */
        friend std::ostream& operator<<(std::ostream& output_out, Buffer &buf_in);
        
        /**
         * @brief   Deserializes buffer data.
         */
        friend std::istream& operator>>(std::istream& s_in, Buffer &buf_out);
    };
}

#endif //BUFFER_H
