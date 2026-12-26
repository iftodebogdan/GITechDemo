#pragma once

namespace Synesthesia3D
{
    struct NullHandleType {};
    constexpr NullHandleType NullHandle {}; /**< @brief Converts to an empty handle of any type. */

    /**
     * @brief   Refers to a resource of type T owned by the @ref ResourceManager.
     *
     * @details A handle is a plain value, so it can be copied and stored freely. A default constructed
     *          handle refers to no resource. Once the resource is released, its handles become stale:
     *          they never refer to another resource, even though the slot they point to is reused.
     *
     * @see     ResourcePool
     */
    template <typename T>
    struct Handle
    {
        unsigned int nValue = 0;    /**< @brief Generation and slot, packed by the @ref ResourcePool, or 0 for no resource. */

        Handle() = default;
        Handle(const NullHandleType) {}

        /**
         * @brief   Whether the handle was given to a resource, which may have been released since.
         */
        explicit operator bool() const { return nValue != 0; }

        friend bool operator==(const Handle& a, const Handle& b) { return a.nValue == b.nValue; }
        friend bool operator!=(const Handle& a, const Handle& b) { return a.nValue != b.nValue; }
    };
}
