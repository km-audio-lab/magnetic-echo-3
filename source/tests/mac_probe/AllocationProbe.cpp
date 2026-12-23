#include "AllocationProbe.h"

#include <cerrno>

namespace smoke::allocation
{
thread_local bool guarded = false;
thread_local std::size_t calls = 0;
}

#if defined(__GLIBC__) && MAG_TEST_ALLOC
// Linux smoke host only. The executable exports these entry points so calls
// by the loaded VST3 are observed as well as calls by the test itself.
extern "C" {
void* __libc_malloc(std::size_t);
void* __libc_calloc(std::size_t, std::size_t);
void* __libc_realloc(void*, std::size_t);
void* __libc_memalign(std::size_t, std::size_t);
}

static void count() noexcept
{
    if (smoke::allocation::guarded)
        ++smoke::allocation::calls;
}

extern "C" void* malloc(std::size_t size) noexcept
{
    count();
    return __libc_malloc(size);
}

extern "C" void* calloc(std::size_t n, std::size_t size) noexcept
{
    count();
    return __libc_calloc(n, size);
}

extern "C" void* realloc(void* p, std::size_t size) noexcept
{
    count();
    return __libc_realloc(p, size);
}

extern "C" void* aligned_alloc(std::size_t alignment, std::size_t size) noexcept
{
    count();
    return __libc_memalign(alignment, size);
}

extern "C" int posix_memalign(void** result, std::size_t alignment, std::size_t size) noexcept
{
    count();
    if (alignment < sizeof(void*) || (alignment & (alignment - 1)) != 0)
        return EINVAL;
    const int savedErrno = errno;
    auto* p = __libc_memalign(alignment, size);
    errno = savedErrno;
    if (p == nullptr)
        return ENOMEM;
    *result = p;
    return 0;
}
#endif
