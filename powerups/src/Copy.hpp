#pragma once

// The USA Gold symbols for memcpy and __aeabi_memcpy both point to the
// ARM EABI helper at 0x119D3C. It advances r0. Declare its actual void
// result so the optimizer cannot reuse r0 as the original destination.
extern "C" void copyBytes(void*, const void*, unsigned) asm("__aeabi_memcpy");
