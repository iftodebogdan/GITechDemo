#pragma once

#include <assert.h>
#include <mutex>
#include <shared_mutex>
#include <vector>

#include <Synesthesia3D/Handle.h>

namespace Synesthesia3D
{
    /**
     * @brief   Thread safe storage for pointers to resources of type T, which are looked up by handle.
     *
     * @details Every slot counts how many times it has been used (its generation), and a handle is only valid
     *          for the generation it was created for. The resources themselves are created and deleted by the
     *          @ref ResourceManager.
     *
     * @see     Handle
     */
    template <typename T>
    class ResourcePool
    {
    public:
        /**
         * @brief   Adds a resource.
         *
         * @return  The resource's handle, or an empty one if the pool is full.
         */
        const Handle<T> Add(T* const resource)
        {
            assert(resource);

            std::unique_lock<std::shared_mutex> lock(m_tLock);

            unsigned int slot;
            if (!m_arrFreeSlots.empty())
            {
                slot = m_arrFreeSlots.back();
                m_arrFreeSlots.pop_back();
            }
            else
            {
                slot = (unsigned int)m_arrSlots.size();
                assert(slot < MaxSlots);
                if (slot >= MaxSlots)
                    return NullHandle;
                m_arrSlots.push_back(Slot());
            }

            m_arrSlots[slot].pResource = resource;
            m_nCount++;

            Handle<T> handle;
            handle.nValue = (m_arrSlots[slot].nGeneration << SlotBits) | slot;
            return handle;
        }

        /**
         * @brief   Looks up a resource.
         *
         * @return  The resource, or nullptr if the handle is empty or stale.
         */
        T* Get(const Handle<T> handle) const
        {
            std::shared_lock<std::shared_mutex> lock(m_tLock);
            return IsValid(handle) ? m_arrSlots[GetSlot(handle)].pResource : nullptr;
        }

        /**
         * @brief   Removes a resource, which makes all of its handles stale.
         *
         * @return  The resource, which the caller has to delete, or nullptr if the handle is empty or stale.
         */
        T* Remove(const Handle<T> handle)
        {
            std::unique_lock<std::shared_mutex> lock(m_tLock);
            return IsValid(handle) ? RemoveSlot(GetSlot(handle)) : nullptr;
        }

        /**
         * @brief   Removes all resources.
         *
         * @return  The resources, which the caller has to delete, in the order of their slots.
         */
        const std::vector<T*> RemoveAll()
        {
            std::unique_lock<std::shared_mutex> lock(m_tLock);

            std::vector<T*> arrResources;
            for (unsigned int slot = 0; slot < m_arrSlots.size(); slot++)
                if (m_arrSlots[slot].pResource)
                    arrResources.push_back(RemoveSlot(slot));

            return arrResources;
        }

        /**
         * @brief   Finds the first resource for which the predicate returns true.
         *
         * @return  The resource's handle, or an empty one if there is no such resource.
         */
        template <typename Predicate>
        const Handle<T> Find(const Predicate predicate) const
        {
            std::shared_lock<std::shared_mutex> lock(m_tLock);

            Handle<T> handle;
            for (unsigned int slot = 0; slot < m_arrSlots.size(); slot++)
                if (m_arrSlots[slot].pResource && predicate(*m_arrSlots[slot].pResource))
                {
                    handle.nValue = (m_arrSlots[slot].nGeneration << SlotBits) | slot;
                    break;
                }

            return handle;
        }

        /**
         * @brief   Calls a function for every resource.
         *
         * @warning The pool is locked meanwhile, so the function must not add or remove resources of the same type.
         */
        template <typename Function>
        void ForEach(const Function function) const
        {
            std::shared_lock<std::shared_mutex> lock(m_tLock);

            for (unsigned int slot = 0; slot < m_arrSlots.size(); slot++)
                if (m_arrSlots[slot].pResource)
                    function(*m_arrSlots[slot].pResource);
        }

        /**
         * @brief   Gets the number of resources in the pool.
         */
        const unsigned int GetCount() const
        {
            std::shared_lock<std::shared_mutex> lock(m_tLock);
            return m_nCount;
        }

    private:
        enum : unsigned int
        {
            SlotBits        = 16,
            MaxSlots        = 1u << SlotBits,
            MaxGeneration   = 0xFFFFu
        };

        struct Slot
        {
            T*              pResource   = nullptr;
            unsigned int    nGeneration = 1;
        };

        static const unsigned int GetSlot(const Handle<T> handle) { return handle.nValue & (MaxSlots - 1); }

        const bool IsValid(const Handle<T> handle) const
        {
            const unsigned int slot = GetSlot(handle);
            return slot < m_arrSlots.size() && m_arrSlots[slot].pResource
                && m_arrSlots[slot].nGeneration == handle.nValue >> SlotBits;
        }

        T* RemoveSlot(const unsigned int slot)
        {
            T* const resource = m_arrSlots[slot].pResource;
            m_arrSlots[slot].pResource = nullptr;
            m_nCount--;

            // A slot that has run out of generations is never used again,
            // otherwise the handles from its first use would become valid
            if (++m_arrSlots[slot].nGeneration <= MaxGeneration)
                m_arrFreeSlots.push_back(slot);

            return resource;
        }

        std::vector<Slot>           m_arrSlots;
        std::vector<unsigned int>   m_arrFreeSlots;
        unsigned int                m_nCount = 0;
        mutable std::shared_mutex   m_tLock;
    };
}
