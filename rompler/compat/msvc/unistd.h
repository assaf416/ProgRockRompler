/* MSVC compat for the few POSIX bits setBfree uses. */
#pragma once
#include <io.h>
#include <direct.h>
#include <process.h>
#include <stddef.h>
#include <sys/types.h>
#ifndef ssize_t
typedef __int64 ssize_t;
#endif
#ifndef R_OK
#define R_OK 4
#endif
#ifndef W_OK
#define W_OK 2
#endif
#define access _access
#define unlink _unlink
