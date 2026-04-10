#pragma once

#include <wums/reent_internal.h>

void *wums_backend_get_context(const void *pluginId, wums_loader_init_reent_errors_t_ *outError);

void *wums_backend_set_sentinel();

void wums_backend_restore_head(void *oldHead);

bool wums_backend_register_context(const void *pluginId, void *reentPtr, void (*cleanupFn)(void *), void *oldHead);

void ClearDanglingReentPtr();