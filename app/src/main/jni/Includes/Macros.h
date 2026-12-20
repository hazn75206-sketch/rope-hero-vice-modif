// thanks to shmoo and joeyjurjens for the usefull stuff under this comment.
#ifndef ANDROID_MOD_MENU_MACROS_H
#define ANDROID_MOD_MENU_MACROS_H

#if defined(__aarch64__) //Compile for arm64 lib only
#include <And64InlineHook/And64InlineHook.hpp>
#include <sys/mman.h>
#include <stdint.h>
#include <stdlib.h>

#else //Compile for armv7 lib only. Do not worry about greyed out highlighting code, it still works
#include <Substrate/SubstrateHook.h>
#include <Substrate/CydiaSubstrate.h>

#endif

#if defined(__aarch64__)
#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000
#endif

static const uintptr_t HANZ_NEAR_LIMIT = 0x7000000ULL;
static const size_t HANZ_NEAR_PAGE_SIZE = 4096;
static const size_t HANZ_NEAR_STUB_SIZE = 16;
static const int HANZ_NEAR_MAX_PAGES = 4;

struct HanzNearPage {
    uint8_t *base;
    size_t used;
};

static HanzNearPage hanz_near_pages[HANZ_NEAR_MAX_PAGES] = {};
static int hanz_near_page_count = 0;

static bool hanzNearTarget(uintptr_t addr, uintptr_t target) {
    long long diff = (long long) addr - (long long) target;
    return diff > -(long long) HANZ_NEAR_LIMIT && diff < (long long) HANZ_NEAR_LIMIT;
}

static void *hanzMapNearPage(void *target_ptr) {
    uintptr_t target = (uintptr_t) target_ptr;
    uintptr_t base = target & ~(uintptr_t) 0xFFF;
    static const uintptr_t steps[] = {0x100000ULL, 0x10000ULL, 0x1000ULL};
    for (size_t s = 0; s < sizeof(steps) / sizeof(steps[0]); s++) {
        uintptr_t step = steps[s];
        for (uintptr_t off = step; off <= HANZ_NEAR_LIMIT; off += step) {
            for (int dir = -1; dir <= 1; dir += 2) {
                uintptr_t hint = (uintptr_t) ((intptr_t) base + (intptr_t) dir * (intptr_t) off);
                if (hint < 0x10000ULL) continue;
                void *p = mmap((void *) hint, HANZ_NEAR_PAGE_SIZE,
                               PROT_READ | PROT_WRITE | PROT_EXEC,
                               MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
                if (p == MAP_FAILED) continue;
                if (hanzNearTarget((uintptr_t) p, target)) return p;
                munmap(p, HANZ_NEAR_PAGE_SIZE);
            }
        }
    }
    return NULL;
}

static void *hanz_alloc_near(void *target_ptr) {
    uintptr_t target = (uintptr_t) target_ptr;
    for (int i = 0; i < hanz_near_page_count; i++) {
        HanzNearPage *page = &hanz_near_pages[i];
        if (page->used + HANZ_NEAR_STUB_SIZE > HANZ_NEAR_PAGE_SIZE) continue;
        void *stub = page->base + page->used;
        if (!hanzNearTarget((uintptr_t) stub, target)) continue;
        page->used += HANZ_NEAR_STUB_SIZE;
        return stub;
    }
    if (hanz_near_page_count >= HANZ_NEAR_MAX_PAGES) return NULL;
    void *new_page = hanzMapNearPage(target_ptr);
    if (new_page == NULL) return NULL;
    HanzNearPage *page = &hanz_near_pages[hanz_near_page_count++];
    page->base = (uint8_t *) new_page;
    page->used = HANZ_NEAR_STUB_SIZE;
    return new_page;
}

static void *hanz_make_stub(void *target, void *replace) {
    if (((uintptr_t) target & 3u) != 0) return NULL;
    void *stub = hanz_alloc_near(target);
    if (stub == NULL) return NULL;
    uint32_t *w = (uint32_t *) stub;
    w[0] = 0x58000051u;
    w[1] = 0xD61F0220u;
    *(uint64_t *) (w + 2) = (uint64_t) replace;
    __builtin___clear_cache((char *) stub, (char *) stub + 16);
    return stub;
}
#endif

void hook(void *offset, void* ptr, void **orig)
{
#if defined(__aarch64__)
    if (offset == NULL) {
        hanzLog("HOOK_SKIP target=null");
        return;
    }
    void *replacement = hanz_make_stub(offset, ptr);
    if (replacement == NULL) {
        hanzLog("HOOK_SKIP target=%p reason=no_near_stub", offset);
        return;
    }
    long long diff = (long long) ((uintptr_t) replacement - (uintptr_t) offset);
    A64HookFunction(offset, replacement, orig);
    hanzLog("HOOK target=%p orig=%p mode=near_stub stub=%p diff=%lld",
            offset, orig ? *orig : NULL, replacement, diff);
#else
    MSHookFunction(offset, ptr, orig);
#endif
}

#define HOOK(offset, ptr, orig) hook((void *)getAbsoluteAddress(targetLibName, string2Offset(OBFUSCATE(offset))), (void *)ptr, (void **)&orig)
#define HOOK_LIB(lib, offset, ptr, orig) hook((void *)getAbsoluteAddress(OBFUSCATE(lib), string2Offset(OBFUSCATE(offset))), (void *)ptr, (void **)&orig)

#define HOOK_NO_ORIG(offset, ptr) hook((void *)getAbsoluteAddress(targetLibName, string2Offset(OBFUSCATE(offset))), (void *)ptr, NULL)
#define HOOK_LIB_NO_ORIG(lib, offset, ptr) hook((void *)getAbsoluteAddress(OBFUSCATE(lib), string2Offset(OBFUSCATE(offset))), (void *)ptr, NULL)

#define HOOKSYM(sym, ptr, org) hook(dlsym(dlopen(targetLibName, 4), OBFUSCATE(sym)), (void *)ptr, (void **)&org)
#define HOOKSYM_LIB(lib, sym, ptr, org) hook(dlsym(dlopen(OBFUSCATE(lib), 4), OBFUSCATE(sym)), (void *)ptr, (void **)&org)

#define HOOKSYM_NO_ORIG(sym, ptr)  hook(dlsym(dlopen(targetLibName, 4), OBFUSCATE(sym)), (void *)ptr, NULL)
#define HOOKSYM_LIB_NO_ORIG(lib, sym, ptr) hook(dlsym(dlopen(OBFUSCATE(lib), 4), OBFUSCATE(sym)), (void *)ptr, NULL)

std::vector<MemoryPatch> memoryPatches;
std::vector<uint64_t> offsetVector;

// Patching a offset without switch.
void patchOffset(const char *fileName, uint64_t offset, std::string hexBytes, bool isOn) {

    MemoryPatch patch = MemoryPatch::createWithHex(fileName, offset, hexBytes);

    //Check if offset exists in the offsetVector
    if (std::find(offsetVector.begin(), offsetVector.end(), offset) != offsetVector.end()) {
        //LOGE(OBFUSCATE("Already exists"));
        std::vector<uint64_t>::iterator itr = std::find(offsetVector.begin(), offsetVector.end(), offset);
        patch = memoryPatches[std::distance(offsetVector.begin(), itr)]; //Get index of memoryPatches vector
    } else {
        memoryPatches.push_back(patch);
        offsetVector.push_back(offset);
        //LOGI(OBFUSCATE("Added"));
    }

    if (!patch.isValid()) {
        LOGE(OBFUSCATE("Failing offset: 0x%llu, please re-check the hex"), offset);
        return;
    }
    if (isOn) {
        if (!patch.Modify()) {
            LOGE(OBFUSCATE("Something went wrong while patching this offset: 0x%llu"), offset);
        }
    } else {
        if (!patch.Restore()) {
            LOGE(OBFUSCATE("Something went wrong while restoring this offset: 0x%llu"), offset);
        }
    }
}

void patchOffsetSym(uintptr_t absolute_address, std::string hexBytes, bool isOn) {

    MemoryPatch patch = MemoryPatch::createWithHex(absolute_address, hexBytes);

    //Check if offset exists in the offsetVector
    if (std::find(offsetVector.begin(), offsetVector.end(), absolute_address) != offsetVector.end()) {
        //LOGE(OBFUSCATE("Already exists"));
        std::vector<uint64_t>::iterator itr = std::find(offsetVector.begin(), offsetVector.end(), absolute_address);
        patch = memoryPatches[std::distance(offsetVector.begin(), itr)]; //Get index of memoryPatches vector
    } else {
        memoryPatches.push_back(patch);
        offsetVector.push_back(absolute_address);
        //LOGI(OBFUSCATE("Added"));
    }

    if (!patch.isValid()) {
        LOGE(OBFUSCATE("Failing offset: 0x%llu, please re-check the hex"), absolute_address);
        return;
    }
    if (isOn) {
        if (!patch.Modify()) {
            LOGE(OBFUSCATE("Something went wrong while patching this offset: 0x%llu"), absolute_address);
        }
    } else {
        if (!patch.Restore()) {
            LOGE(OBFUSCATE("Something went wrong while restoring this offset: 0x%llu"), absolute_address);
        }
    }
}

#define PATCH(offset, hex) patchOffset(targetLibName, string2Offset(OBFUSCATE(offset)), OBFUSCATE(hex), true)
#define PATCH_LIB(lib, offset, hex) patchOffset(OBFUSCATE(lib), string2Offset(OBFUSCATE(offset)), OBFUSCATE(hex), true)

#define PATCH_SYM(sym, hex) patchOffset(dlsym(dlopen(targetLibName, 4), OBFUSCATE(sym)), OBFUSCATE(hex), true)
#define PATCH_LIB_SYM(lib, sym, hex) patchOffset(dlsym(dlopen(lib, 4), OBFUSCATE(sym)), OBFUSCATE(hex), true)

#define PATCH_SWITCH(offset, hex, boolean) patchOffset(targetLibName, string2Offset(OBFUSCATE(offset)), OBFUSCATE(hex), boolean)
#define PATCH_LIB_SWITCH(lib, offset, hex, boolean) patchOffset(OBFUSCATE(lib), string2Offset(OBFUSCATE(offset)), OBFUSCATE(hex), boolean)

#define PATCH_SYM_SWITCH(sym, hex, boolean) patchOffsetSym((uintptr_t)dlsym(dlopen(targetLibName, 4), OBFUSCATE(sym)), OBFUSCATE(hex), boolean)
#define PATCH_LIB_SYM_SWITCH(lib, sym, hex, boolean) patchOffsetSym((uintptr_t)dlsym(dlopen(lib, 4), OBFUSCATE(sym)), OBFUSCATE(hex), boolean)

#define RESTORE(offset) patchOffset(targetLibName, string2Offset(OBFUSCATE(offset)), "", false)
#define RESTORE_LIB(lib, offset) patchOffset(OBFUSCATE(lib), string2Offset(OBFUSCATE(offset)), "", false)

#define RESTORE_SYM(sym) patchOffsetSym((uintptr_t)dlsym(dlopen(targetLibName, 4), OBFUSCATE(sym)), "", false)
#define RESTORE_LIB_SYM(lib, sym) patchOffsetSym((uintptr_t)dlsym(dlopen(lib, 4), OBFUSCATE(sym)), "", false)

#endif //ANDROID_MOD_MENU_MACROS_H