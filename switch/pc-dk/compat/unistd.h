#pragma once
#include <cstddef>
#include <cstdint>
#include <io.h>
#include <malloc.h>
struct mallinfo { size_t arena, ordblks, uordblks, fordblks, keepcost; };
inline struct mallinfo mallinfo() { return {0, 0, 0, size_t(2) << 30, 0}; }
inline int fsync(int) { return 0; }
inline void* sbrk(intptr_t) { return nullptr; }
