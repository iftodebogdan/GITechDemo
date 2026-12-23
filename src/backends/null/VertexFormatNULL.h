#ifndef VERTEXFORMATNULL_H
#define VERTEXFORMATNULL_H

#include <Synesthesia3D/VertexFormat.h>

namespace Synesthesia3D
{
    //This is the NULL implementation of the VertexFormat class
    class VertexFormatNULL : public VertexFormat
    {
    public:
        void    Enable() {}
        void    Disable() {}
        void    Update() {}

        void    Bind() {}
        void    Unbind() {}

    private:
        VertexFormatNULL(const unsigned int attributeCount)
            : VertexFormat(attributeCount) {}
        ~VertexFormatNULL() {}

        friend class ResourceManagerNULL;
    };
}

#endif //VERTEXFORMATNULL_H
