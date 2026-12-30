#pragma once

/// Session accessors exposed on the qtclient-provided Mod API (C only).

#include "qtclient/abi/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** qtclient OS string: "windows" | "mac" | "linux" | other. Buf must be >= 32. */
typedef void (*QtClientOsNameFn)(char* buf, size_t buf_len);


#ifdef __cplusplus
}
#endif
