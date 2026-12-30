#pragma once

/// Internal: filled Mod API table for runtime Mod MODULE load.
#include "qtclient/abi/mod_api_v1.h"

#ifdef __cplusplus
extern "C" {
#endif

const QtClientModApiV1* qtclient_mod_api_v1(void);

#ifdef __cplusplus
}
#endif
