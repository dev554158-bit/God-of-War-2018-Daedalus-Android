// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstddef>
#include <cstdlib>
#include <new>
#include <type_traits>
#include <sys/mman.h>

namespace Gow200 {
// A zero-filled anonymous mapping keeps the contiguous array required by
// uniform() without writing a byte to guest regions that were never mapped.
// Storage and object lifetimes start before any fault handler is registered.
template<class T, std::size_t Count>
class Pages {
    static_assert(std::is_trivial_v<T> && sizeof(T)==2 && alignof(T)==1);
    static constexpr auto bytes=Count*sizeof(T);
    T* data;
public:
    Pages() {
        void* p=::mmap(nullptr,bytes,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
        if (p==MAP_FAILED) std::abort();
        // Default initialization of trivial elements preserves mmap's zeros.
        data=::new(p) T[Count];
    }
    ~Pages() { ::munmap(data,bytes); }
    Pages(const Pages&)=delete;
    Pages& operator=(const Pages&)=delete;
    T& operator[](std::size_t i) noexcept { return data[i]; }
};
}
