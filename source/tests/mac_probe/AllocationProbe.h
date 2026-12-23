#pragma once

#include <cstddef>
#include <cstdlib>

namespace smoke::allocation
{
#if defined(__GLIBC__) && MAG_TEST_ALLOC
inline constexpr bool available = true;
#else
inline constexpr bool available = false;
#endif
extern thread_local bool guarded;
extern thread_local std::size_t calls;
} // namespace smoke::allocation
