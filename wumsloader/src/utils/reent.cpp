#include "reent.h"

#include "globals.h"
#include "logger.h"

#include <wums/reent_internal.h>

#include <coreinit/debug.h>
#include <coreinit/thread.h>

#include <coreinit/cache.h>
#include <coreinit/mutex.h>
#include <cstdlib>
#include <mutex>
#include <vector>

#define __WUMS_CONTEXT_THREAD_SPECIFIC_ID 0
#define WUMS_REENT_ALLOC_SENTINEL         ((__wums_reent_node *) 0xFFFFFFFF)
#define WUMS_REENT_NODE_VERSION           1
#define WUMS_REENT_NODE_MAGIC             0x57554D53 // WUMS

void wums_set_thread_specific_ex(const int id, void *value, OSThread *thread) {
    if (thread != nullptr) {
        if (id == 0) {
            thread->reserved[1] = reinterpret_cast<uint32_t>(value);
        } else {
            OSReport("wums_set_thread_specific: invalid id\n");
            OSFatal("wums_set_thread_specific: invalid id");
        }
    } else {
        OSReport("wums_set_thread_specific: invalid thread\n");
        OSFatal("wums_set_thread_specific: invalid thread");
    }
    OSMemoryBarrier();
}

void *wums_get_thread_specific_ex(const int id, const OSThread *thread) {
    if (thread != nullptr) {
        if (id == 0) {
            return reinterpret_cast<void *>(thread->reserved[1]);
        } else {
            OSReport("wums_get_thread_specific: invalid id\n");
            OSFatal("wums_get_thread_specific: invalid id");
        }
    } else {
        OSReport("wums_get_thread_specific: invalid thread\n");
        OSFatal("wums_get_thread_specific: invalid thread\n");
    }
    return nullptr;
}

void wums_set_thread_specific(int id, void *value) {
    return wums_set_thread_specific_ex(id, value, OSGetCurrentThread());
}

void *wums_get_thread_specific(int id) {
    return wums_get_thread_specific_ex(id, OSGetCurrentThread());
}

struct __wums_reent_node {
    uint32_t magic;
    uint32_t version;
    __wums_reent_node *next;

    const void *moduleId;
    void *reentPtr;            // The ABI payload
    void (*cleanupFn)(void *); // The trampoline to clean up the payload
    OSThreadCleanupCallbackFn savedCleanup;
};


namespace {

class MutexWrapper {
public:
    MutexWrapper() = default;

    void init(const char *name) {
        OSInitMutexEx(&mutex, name);
    }

    void lock() {
        OSLockMutex(&mutex);
    }

    void unlock() {
        OSUnlockMutex(&mutex);
    }

private:
    OSMutex mutex{};
};

MutexWrapper gMutexWrapperReent;

std::vector<__wums_reent_node *> sGlobalNodesCopy;
std::vector<__wums_reent_node *> sGlobalNodes;

void removeNodeFromListsSafe(__wums_reent_node *curr) {
    std::lock_guard lock(gMutexWrapperReent);
    if (const auto it = std::ranges::find(sGlobalNodes, curr); it != sGlobalNodes.end()) {
        *it = sGlobalNodes.back();
        sGlobalNodes.pop_back();
    }
}
} // namespace

/*
 * This function is expected to be called exactly once at the start of each new application cycle.
 * It acts as a garbage collector for nodes left behind by the previous application.
 * Leftover nodes typically occur when threads are forcefully killed before they can execute
 * their cleanup callbacks, or if a thread's cleanup function was wrongly overridden.
 *
 * Mechanism: Since threads do not survive across application boundaries, any node we
 * observe across multiple cycles is guaranteed to be a dangling pointer from a dead thread.
 */
void ClearDanglingReentPtr() {
    std::lock_guard lock(gMutexWrapperReent);

    {
        // Free everything that's currently in *sGlobalNodesCopy*
        auto *oldHead = wums_backend_set_sentinel();
        for (const auto nodeToFree : sGlobalNodesCopy) {
            if (nodeToFree->cleanupFn) {
                DEBUG_FUNCTION_LINE_VERBOSE("[%p] Call cleanupFn(%p) for node %p (dangling)", OSGetCurrentThread(), nodeToFree->reentPtr, nodeToFree);
                nodeToFree->cleanupFn(nodeToFree->reentPtr);
            }
            DEBUG_FUNCTION_LINE_VERBOSE("[%p] Free node %p (dangling)", OSGetCurrentThread(), nodeToFree);
            free(nodeToFree);
        }
        sGlobalNodesCopy.clear();
        wums_backend_restore_head(oldHead);
    }

    // Then move the node current list into sGlobalNodesCopy.
    sGlobalNodesCopy = std::move(sGlobalNodes);
    sGlobalNodes.clear();
}

static void __wums_thread_cleanup(OSThread *thread, void *stack) {
    auto *head = static_cast<__wums_reent_node *>(wums_get_thread_specific(__WUMS_CONTEXT_THREAD_SPECIFIC_ID));

    if (!head || head == WUMS_REENT_ALLOC_SENTINEL || head->magic != WUMS_REENT_NODE_MAGIC) {
        return;
    }

    OSThreadCleanupCallbackFn savedCleanup = head->savedCleanup;

    // Set to effective global during free to prevent malloc re-entrancy loops
    wums_set_thread_specific(__WUMS_CONTEXT_THREAD_SPECIFIC_ID, WUMS_REENT_ALLOC_SENTINEL);

    auto *curr = head;
    while (curr) {
        __wums_reent_node *next = curr->next;
        if (curr->magic == WUMS_REENT_NODE_MAGIC && curr->version >= 1) {
            if (curr->cleanupFn) {
                DEBUG_FUNCTION_LINE_VERBOSE("[%p] Call cleanupFn(%p) for node %p", thread, curr->reentPtr, curr);
                curr->cleanupFn(curr->reentPtr);
            }

            removeNodeFromListsSafe(curr);

            DEBUG_FUNCTION_LINE_VERBOSE("[%p] Free node %p", thread, curr);
            free(curr);
        }

        curr = next;
    }

    wums_set_thread_specific(__WUMS_CONTEXT_THREAD_SPECIFIC_ID, nullptr);

    // Chain to previous OS callback
    if (savedCleanup) {
        DEBUG_FUNCTION_LINE_VERBOSE("[%p] Call saved cleanup function %p", thread, savedCleanup);
        savedCleanup(thread, stack);
    }
}

void *wums_backend_get_context(const void *moduleId, wums_loader_init_reent_errors_t_ *outError) {
    if (!outError) {
        OSFatal("Called wums_backend_get_context with error nullptr");
        return nullptr;
    }

    if (!OSGetCurrentThread()) {
        *outError = WUMSReent_ERROR_NO_THREAD;
        return nullptr;
    }

    auto *head = static_cast<__wums_reent_node *>(wums_get_thread_specific(__WUMS_CONTEXT_THREAD_SPECIFIC_ID));

    if (head == WUMS_REENT_ALLOC_SENTINEL) {
        *outError = WUMSReent_ERROR_GLOBAL_REENT_REQUESTED;
        return nullptr;
    }
    if (head && head->magic != WUMS_REENT_NODE_MAGIC) {
        *outError = WUMSReent_ERROR_GLOBAL_REENT_REQUESTED;
        return nullptr;
    }

    const __wums_reent_node *curr = head;
    while (curr) {
        if (curr->version >= 1 && curr->moduleId == moduleId) {
            return curr->reentPtr;
        }
        curr = curr->next;
    }

    *outError = WUMSReent_ERROR_NONE;

    return nullptr;
}

void *wums_backend_set_sentinel() {
    DEBUG_FUNCTION_LINE_VERBOSE("[%p] Set sentinel", OSGetCurrentThread());
    auto *head = wums_get_thread_specific(__WUMS_CONTEXT_THREAD_SPECIFIC_ID);
    wums_set_thread_specific(__WUMS_CONTEXT_THREAD_SPECIFIC_ID, WUMS_REENT_ALLOC_SENTINEL);
    return head;
}

void wums_backend_restore_head(void *oldHead) {
    DEBUG_FUNCTION_LINE_VERBOSE("[%p] Set head to %p", OSGetCurrentThread(), oldHead);
    wums_set_thread_specific(__WUMS_CONTEXT_THREAD_SPECIFIC_ID, oldHead);
}

bool wums_backend_register_context(const void *moduleId, void *reentPtr, void (*cleanupFn)(void *), void *oldHeadVoid) {
    auto *oldHead = static_cast<__wums_reent_node *>(oldHeadVoid);

    auto *newNode = static_cast<__wums_reent_node *>(malloc(sizeof(__wums_reent_node)));
    if (!newNode) {
        return false;
    }

    newNode->magic        = WUMS_REENT_NODE_MAGIC;
    newNode->version      = WUMS_REENT_NODE_VERSION;
    newNode->next         = oldHead;
    newNode->moduleId     = moduleId;
    newNode->reentPtr     = reentPtr;
    newNode->cleanupFn    = cleanupFn;
    newNode->savedCleanup = nullptr;

    if (oldHead == nullptr || oldHead == WUMS_REENT_ALLOC_SENTINEL || oldHead->magic != WUMS_REENT_NODE_MAGIC || oldHead->version < WUMS_REENT_NODE_VERSION) {
        DEBUG_FUNCTION_LINE_VERBOSE("[%p] Set OSSetThreadCleanupCallback for node %p", OSGetCurrentThread(), newNode);
        newNode->savedCleanup = OSSetThreadCleanupCallback(OSGetCurrentThread(), &__wums_thread_cleanup);
    } else {
        DEBUG_FUNCTION_LINE_VERBOSE("[%p] Add to existing cleanup chain for node %p", OSGetCurrentThread(), newNode);
        newNode->savedCleanup = oldHead->savedCleanup;
        oldHead->savedCleanup = nullptr;
    }
    OSMemoryBarrier();

    wums_set_thread_specific(__WUMS_CONTEXT_THREAD_SPECIFIC_ID, newNode);

    {
        std::lock_guard lock(gMutexWrapperReent);
        sGlobalNodes.push_back(newNode);
        DEBUG_FUNCTION_LINE_VERBOSE("[%p] Registered reent ptr %p as node %p", OSGetCurrentThread(), reentPtr, newNode);
    }

    return true;
}