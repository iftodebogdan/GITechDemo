#ifndef ARTIST_PARAMETER_H_
#define ARTIST_PARAMETER_H_

#include <string>
#include <vector>
using namespace std;

namespace GITechDemoApp
{
    class ArtistParameter
    {
        typedef bool (*DropdownFncPtr)(void*, int, const char**);

    public:
        ArtistParameter(
            const char* const name,
            const char* const desc,
            const char* const category,
            void* const param,
            void* const param2,
            const float step,
            const unsigned long long typeHash,
            const float defaultValue);

        ~ArtistParameter();

        enum ArtistParameterDataType
        {
            APDT_FLOAT = 0,
            APDT_INT,
            //APDT_UINT,
            APDT_BOOL,
            APDT_GPU_FLOAT,
            APDT_DROPDOWN,
            APDT_MAX,
            APDT_NOT_SUPPORTED
        };

                const string            GetName() const { return m_szName; };
                const string            GetDescription() const { return m_szDesc; }
                const string            GetCategoryName() const { return m_szCategory; }
        const ArtistParameterDataType   GetDataType() const;
                const bool              IsDataType(const ArtistParameterDataType type) const;
                    float&              GetParameterAsFloat() const { assert(IsDataType(APDT_FLOAT) || IsDataType(APDT_GPU_FLOAT)); return *(float*)m_pParam; }
                    int&                GetParameterAsInt() const { assert(IsDataType(APDT_INT)); return *(int*)m_pParam; }
        //        unsigned int&           GetParameterAsUInt() const { assert(IsDataType(APDT_UINT)); return *(unsigned int*)m_pParam; }
                    bool&               GetParameterAsBool() const { assert(IsDataType(APDT_BOOL)); return *(bool*)m_pParam; }
                DropdownFncPtr          GetParameterAsDropdownFncPtr() const { assert(IsDataType(APDT_DROPDOWN)); return (DropdownFncPtr)m_pParam; }
                    int&                GetDropdownIndex() { assert(IsDataType(APDT_DROPDOWN)); return *(int*)m_pParam2; }

                    float               GetStepValue() const { return m_fStepValue; }
                    float               GetDefaultValue() const { return m_fDefaultValue; }

        static ArtistParameter* const   GetParameterByIdx(const unsigned int idx);
        static const unsigned int       GetParameterCount() { return (unsigned int)ms_arrParams.size(); }

    protected:
        string m_szName;
        string m_szDesc;
        string m_szCategory;
        void* m_pParam;
        void* m_pParam2;
        float m_fStepValue;
        unsigned long long m_nTypeHash;
        float m_fDefaultValue;

        static vector<ArtistParameter*> ms_arrParams;
        static const unsigned long long ms_TypeHash[APDT_MAX];
    };
}

#endif //ARTIST_PARAMETER_MANAGER_H_