/* Most of Steinbergs defs are from stdint. We replace them with these, */
/* cause 900 character function signatures are obnoxious. */
#ifndef SO_TYPEDEFS_H
#define SO_TYPEDEFS_H
#include <stdint.h>
#include <stddef.h>

typedef char x8;
typedef short x16;
typedef int x32;
typedef long x64;

typedef int8_t i8;
typedef int16_t i16;
typedef int32_t i32;
typedef int64_t i64;

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

typedef float f32;
typedef double f64;
#endif