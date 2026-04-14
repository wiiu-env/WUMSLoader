#pragma once

bool wums_backend_get_context(const void *pluginId, void **voidPtr);

bool wums_backend_register_context(const void *pluginId, void *reentPtr, void (*cleanupFn)(void *));

void ClearDanglingReentPtr();