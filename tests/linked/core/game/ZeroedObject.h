#pragma once

#include <cstddef>

namespace f4cf::tests
{
    /**
     * Memory for one of the game's objects, all zeros, as no game is there to make one: for what reads its fields only.
     */
    template <class T>
    class ZeroedObject
    {
    public:
        T& get()
        {
            return *reinterpret_cast<T*>(_bytes);
        }

    private:
        alignas(16) std::byte _bytes[sizeof(T)]{};
    };
}
