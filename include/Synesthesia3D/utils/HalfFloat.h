#ifndef HALFFLOAT_H
#define HALFFLOAT_H

#include <Synesthesia3D/Export.h>

namespace Synesthesia3D
{
    /**
     * @brief   Utility class for encoding and decoding 16 bit floating-point numbers.
     */
    class HalfFloat
    {
        unsigned short m_hValue;    /**< @brief 16 bit floating-point value stored in an unsigned short. */

    public:
        /**
         * @brief Constructor
         */
        HalfFloat() { m_hValue = 0; }

        /**
         * @brief Destructor
         */
        ~HalfFloat() { m_hValue = 0; }

        /**
         * @brief Constructor
         *
         * @param[in]   value   Source 32 bit floating-point value to be encoded.
         */
        SYNESTHESIA3D_DLL HalfFloat(const float value);

        /**
         * @brief Operator used for converting a 16 bit floating-point value into a 32 bit floating-point value.
         */
        SYNESTHESIA3D_DLL operator float() const;
    };
}

#endif // HALFFLOAT_H
