namespace Synesthesia3D
{
    template <typename T>
    inline T& VertexBuffer::Position(const unsigned int vertexIdx) const
    {
        unsigned int positionOffset = 0;

        for (int i = 0, n = m_pVertexFormat->GetAttributeCount(); i < n; i++)
            if (m_pVertexFormat->GetAttributeSemantic(i) == VAS_POSITION)
            {
                positionOffset = m_pVertexFormat->GetOffset(i);
                break;
            }

        return *(T*)(m_pData + positionOffset + vertexIdx * GetVertexFormat()->GetStride());
    }

    template <typename T>
    inline T& VertexBuffer::Normal(const unsigned int vertexIdx) const
    {
        unsigned int normalOffset = 0;

        for (int i = 0, n = m_pVertexFormat->GetAttributeCount(); i < n; i++)
            if (m_pVertexFormat->GetAttributeSemantic(i) == VAS_NORMAL)
            {
                normalOffset = m_pVertexFormat->GetOffset(i);
                break;
            }

        return *(T*)(m_pData + normalOffset + vertexIdx * GetVertexFormat()->GetStride());
    }

    template <typename T>
    inline T& VertexBuffer::Tangent(const unsigned int vertexIdx) const
    {
        unsigned int tangentOffset = 0;

        for (int i = 0, n = m_pVertexFormat->GetAttributeCount(); i < n; i++)
            if (m_pVertexFormat->GetAttributeSemantic(i) == VAS_TANGENT)
            {
                tangentOffset = m_pVertexFormat->GetOffset(i);
                break;
            }

        return *(T*)(m_pData + tangentOffset + vertexIdx * GetVertexFormat()->GetStride());
    }

    template <typename T>
    inline T& VertexBuffer::Binormal(const unsigned int vertexIdx) const
    {
        unsigned int binormalOffset = 0;

        for (int i = 0, n = m_pVertexFormat->GetAttributeCount(); i < n; i++)
            if (m_pVertexFormat->GetAttributeSemantic(i) == VAS_BINORMAL)
            {
                binormalOffset = m_pVertexFormat->GetOffset(i);
                break;
            }

        return *(T*)(m_pData + binormalOffset + vertexIdx * GetVertexFormat()->GetStride());
    }

    template <typename T>
    inline T& VertexBuffer::TexCoord(const unsigned int vertexIdx, const unsigned int semanticIdx) const
    {
        unsigned int tcoordOffset = 0;

        for (int i = 0, n = m_pVertexFormat->GetAttributeCount(); i < n; i++)
            if (m_pVertexFormat->GetAttributeSemantic(i) == VAS_TEXCOORD
                && m_pVertexFormat->GetSemanticIndex(i) == semanticIdx)
            {
                tcoordOffset = m_pVertexFormat->GetOffset(i);
                break;
            }

        return *(T*)(m_pData + tcoordOffset + vertexIdx * GetVertexFormat()->GetStride());
    }

    template <typename T>
    inline T& VertexBuffer::Color(const unsigned int vertexIdx, const unsigned int semanticIdx) const
    {
        unsigned int colorOffset = 0;

        for (int i = 0, n = m_pVertexFormat->GetAttributeCount(); i < n; i++)
            if (m_pVertexFormat->GetAttributeSemantic(i) == VAS_COLOR
                && m_pVertexFormat->GetSemanticIndex(i) == semanticIdx)
            {
                colorOffset = m_pVertexFormat->GetOffset(i);
                break;
            }

        return *(T*)(m_pData + colorOffset + vertexIdx * GetVertexFormat()->GetStride());
    }

    template <typename T>
    inline T& VertexBuffer::BlendIndices(const unsigned int vertexIdx) const
    {
        unsigned int blendIndOffset = 0;

        for (int i = 0, n = m_pVertexFormat->GetAttributeCount(); i < n; i++)
            if (m_pVertexFormat->GetAttributeSemantic(i) == VAS_BLENDINDICES)
            {
                blendIndOffset = m_pVertexFormat->GetOffset(i);
                break;
            }

        return *(T*)(m_pData + blendIndOffset + vertexIdx * GetVertexFormat()->GetStride());
    }

    template <typename T>
    inline T& VertexBuffer::BlendWeight(const unsigned int vertexIdx) const
    {
        unsigned int blendWeightOffset = 0;

        for (int i = 0, n = m_pVertexFormat->GetAttributeCount(); i < n; i++)
            if (m_pVertexFormat->GetAttributeSemantic(i) == VAS_BLENDWEIGHT)
            {
                blendWeightOffset = m_pVertexFormat->GetOffset(i);
                break;
            }

        return *(T*)(m_pData + blendWeightOffset + vertexIdx * GetVertexFormat()->GetStride());
    }
}
