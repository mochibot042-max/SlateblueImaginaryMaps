#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void sntp_mgr_start(void);
bool sntp_mgr_is_synced(void);

#ifdef __cplusplus
}
#endif
