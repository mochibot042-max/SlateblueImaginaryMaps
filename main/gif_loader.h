#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int gif_loader_init(void);
const uint8_t *gif_loader_get_blank(size_t *out_size);
void gif_loader_request(void (*cb)(uint8_t *data, size_t size));
void gif_loader_request_named(const char *name, void (*cb)(uint8_t *data, size_t size));

#ifdef __cplusplus
}
#endif
