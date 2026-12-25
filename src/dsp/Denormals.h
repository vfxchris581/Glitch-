#pragma once
#if defined (__SSE2__) || defined (_M_X64)
 #include <immintrin.h>
#endif

namespace pllglitch
{
// For callers without a framework that already does this (the tests and the renderer).
struct ScopedFlushToZero
{
#if defined (__SSE2__) || defined (_M_X64)
    unsigned int saved = _mm_getcsr();
    ScopedFlushToZero()  { _mm_setcsr (saved | 0x8040u); }
    ~ScopedFlushToZero() { _mm_setcsr (saved); }
#else
    ScopedFlushToZero() {}
    ~ScopedFlushToZero() {}
#endif
};
} // namespace pllglitch
