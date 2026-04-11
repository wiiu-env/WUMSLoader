#include "reent.h"

#include "globals.h"
#include "logger.h"

#include <wums/reent_internal.h>

#include <coreinit/debug.h>
#include <coreinit/thread.h>

#include <coreinit/memexpheap.h>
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
std::unordered_set<__wums_reent_node *> sGlobalNodesSeen;
std::vector<__wums_reent_node *> sGlobalNodes;
std::recursive_mutex sGlobalNodesMutex;

void removeNodeFromListsSafe(__wums_reent_node *curr) {
    std::lock_guard lock(sGlobalNodesMutex);
    if (const auto it = std::ranges::find(sGlobalNodes, curr); it != sGlobalNodes.end()) {
        *it = sGlobalNodes.back();
        sGlobalNodes.pop_back();
    }
    sGlobalNodesSeen.erase(curr);
}
} // namespace

void ClearDanglingReentPtr() {
    // This function is expected to be called exactly once at the start of each new application cycle.
    // It acts as a garbage collector for nodes left behind by the previous application.
    // Leftover nodes typically occur when threads are forcefully killed before they can execute
    // their cleanup callbacks, or if a thread's cleanup function was wrongly overridden.
    //
    // Mechanism: Since threads do not survive across application boundaries, any node we
    // observe across multiple cycles is guaranteed to be a dangling pointer from a dead thread.
    std::vector<__wums_reent_node *> snapshot;

    // Snapshot Phase
    //
    // We instantly move the global state to a local variable.
    // This protects us from iterator invalidation and allocator hook re-entrancy.
    // If a plugin registers a new context while we are iterating, it will safely
    // push to the newly emptied global vector without interrupting us.
    {
        std::lock_guard lock(sGlobalNodesMutex);
        snapshot = std::move(sGlobalNodes);
        sGlobalNodes.clear();
    }

    std::vector<__wums_reent_node *> nodesToFree;
    std::vector<__wums_reent_node *> survivingNodes;

    // Iterate over our isolated snapshot
    for (auto *ptr : snapshot) {
        if (!ptr) continue;

        bool isDangling = false;

        {
            std::lock_guard lock(sGlobalNodesMutex);

            if (auto it = sGlobalNodesSeen.find(ptr); it != sGlobalNodesSeen.end()) {
                // We have already seen this address in a previous cycle.
                // This means the node belongs to a dead thread from an older application.
                isDangling = true;
                sGlobalNodesSeen.erase(it);
            } else {
                // If it wasn't found, it might be a valid node created during the current
                // application cycle (e.g., initialized via a hook in an RPL's init function).
                // We add it to the seen list to check against in the NEXT cycle.
                sGlobalNodesSeen.insert(ptr);
            }
        }

        if (isDangling) {
            nodesToFree.push_back(ptr);
        } else {
            survivingNodes.push_back(ptr);
        }
    }

    // Merge the surviving nodes back into the global pool
    {
        std::lock_guard lock(sGlobalNodesMutex);
        // We append instead of overwriting, just in case a hook successfully
        // registered a brand-new node into the empty global list while we were processing.
        sGlobalNodes.insert(sGlobalNodes.end(), survivingNodes.begin(), survivingNodes.end());
    }

    // It is now safe to execute payload cleanups and free the memory.
    // This adds nodes to the global list so we couldn't do is earlier
    for (auto *nodeToFree : nodesToFree) {
        if (nodeToFree->cleanupFn) {
            nodeToFree->cleanupFn(nodeToFree->reentPtr);
        }
        free(nodeToFree);
    }

    DEBUG_FUNCTION_LINE_INFO("Cleaned up %d dangling reent entries.", nodesToFree.size());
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

        if (curr->cleanupFn) {
            curr->cleanupFn(curr->reentPtr);
        }

        removeNodeFromListsSafe(curr);

        free(curr);
        curr = next;
    }

    wums_set_thread_specific(__WUMS_CONTEXT_THREAD_SPECIFIC_ID, nullptr);

    // Chain to previous OS callback
    if (savedCleanup) {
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
    auto *head = wums_get_thread_specific(__WUMS_CONTEXT_THREAD_SPECIFIC_ID);
    wums_set_thread_specific(__WUMS_CONTEXT_THREAD_SPECIFIC_ID, WUMS_REENT_ALLOC_SENTINEL);
    return head;
}

void wums_backend_restore_head(void *oldHead) {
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
        newNode->savedCleanup = OSSetThreadCleanupCallback(OSGetCurrentThread(), &__wums_thread_cleanup);
    } else {
        newNode->savedCleanup = oldHead->savedCleanup;
        oldHead->savedCleanup = nullptr;
    }

    wums_set_thread_specific(__WUMS_CONTEXT_THREAD_SPECIFIC_ID, newNode);

    {
        std::lock_guard lock(sGlobalNodesMutex);
        sGlobalNodes.push_back(newNode);
    }

    return true;
}

/*
void ClearReentDataForModules(const std::vector<WUMSLoader::Modules::ModuleContainer> &modules) {
    auto *curThread = OSGetCurrentThread();

    for (const auto &cur : modules) {
        if (!cur.isLinkedAndLoaded()) {
            continue;
        }

        if (cur.getMetaInformation().getWUMSVersion() <= WUMSLoader::Modules::WUMSVersion(0, 3, 5)) {
            continue;
        }

        const auto startAddress   = cur.getLinkInformation().getStartAddress();
        const auto endAddress   = cur.getLinkInformation().getEndAddress();

        // Zero-allocation deferred free list
        __wums_reent_node *deferredFreeHead = nullptr;

        struct PendingRestore {
            OSThread *thread;
            OSThreadCleanupCallbackFn callback;
        };
        std::vector<PendingRestore> pendingRestores;
        constexpr int PENDING_RESTORES_SIZE = 128;
        // Pre-allocate to prevent malloc() from firing while the scheduler is locked!
        pendingRestores.reserve(PENDING_RESTORES_SIZE);
        {
            // Acquire GLOBAL scheduler lock
            const int state = OSDisableInterrupts();
            __OSLockScheduler(curThread);

            OSThread *t = *reinterpret_cast<OSThread **>(0x100567F8);

            while (t) {
                auto *head = static_cast<__wums_reent_node *>(wums_get_thread_specific_ex(__WUMS_CONTEXT_THREAD_SPECIFIC_ID, t));

                // Safety checks with Sentinel/Magic
                if (!head || head == WUMS_REENT_ALLOC_SENTINEL || head->magic != WUMS_REENT_NODE_MAGIC) {
                    t = t->activeLink.next;
                    continue;
                }

                __wums_reent_node *prev = nullptr;
                auto *curr              = head;

                while (curr) {
                    __wums_reent_node *next = curr->next;
                    auto moduleIdAddr       = reinterpret_cast<uint32_t>(curr->moduleId);

                    // module id lives in the .data/.bss section of a module
                    if (moduleIdAddr >= startAddress && moduleIdAddr < endAddress) {
                        // remove from linked list
                        if (prev) {
                            prev->next = next;
                        } else {
                            head = next;
                            if (curr->savedCleanup) {
                                if (head) {
                                    head->savedCleanup = curr->savedCleanup;
                                } else {
                                    // No WUMS nodes left, mark for restoring.
                                    if (pendingRestores.size() == PENDING_RESTORES_SIZE) {
                                        OSFatal("WUMSBackend pendingRestores size limit hit");
                                    }
                                    pendingRestores.push_back({t, curr->savedCleanup});
                                }
                            }
                        }

                        curr->next       = deferredFreeHead;
                        deferredFreeHead = curr;
                    } else {
                        prev = curr;
                    }
                    curr = next;
                }

                // Restore the updated head to the thread
                wums_set_thread_specific_ex(__WUMS_CONTEXT_THREAD_SPECIFIC_ID, head, t);
                t = t->activeLink.next;
            }

            __OSUnlockScheduler(curThread);
            OSRestoreInterrupts(state);
        }

        for (const auto &restore : pendingRestores) {
            DEBUG_FUNCTION_LINE_VERBOSE("Set cleanup function for thread %p to %p", restore.thread, restore.callback);
            OSSetThreadCleanupCallback(restore.thread, restore.callback);
        }

        // Free removed entries
        auto *oldHead                 = wums_backend_set_sentinel();
        __wums_reent_node *nodeToFree = deferredFreeHead;
        while (nodeToFree) {
            __wums_reent_node *nextNode = nodeToFree->next;
            if (nodeToFree->cleanupFn) {
                nodeToFree->cleanupFn(nodeToFree->reentPtr);
            }
            removeNodeFromListsLocked(nodeToFree);
            free(nodeToFree);

            nodeToFree = nextNode;
        }
        wums_backend_restore_head(oldHead);
    }
}
*/