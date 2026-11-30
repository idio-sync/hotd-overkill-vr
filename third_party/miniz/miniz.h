#pragma once
/* hotd-overkill-vr: only miniz's inflater is vendored (miniz_tinfl.c, miniz_tinfl.h and
   miniz_common.h, unchanged from miniz 3.0.2). This header stands in for miniz's own miniz.h, which
   miniz_tinfl.c includes, with everything but inflating switched off. */
#define MINIZ_NO_STDIO
#define MINIZ_NO_TIME
#define MINIZ_NO_DEFLATE_APIS
#define MINIZ_NO_ARCHIVE_APIS
#define MINIZ_NO_ARCHIVE_WRITING_APIS
#define MINIZ_NO_ZLIB_APIS
/* x86, 32-bit: little-endian, no 64-bit registers; byte-wise loads (no unaligned reads). */
#define MINIZ_LITTLE_ENDIAN 1
#define MINIZ_USE_UNALIGNED_LOADS_AND_STORES 0
#define MINIZ_HAS_64BIT_REGISTERS 0

#include "miniz_common.h"
#include "miniz_tinfl.h"
