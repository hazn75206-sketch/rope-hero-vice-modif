#include <list>
#include <vector>
#include <string.h>
#include <pthread.h>
#include <thread>
#include <cstring>
#include <cstdint>
#include <jni.h>
#include <unistd.h>
#include <fstream>
#include <iostream>
#include <dlfcn.h>
#include "Includes/Logger.h"
#include "Includes/obfuscate.h"
#include "Includes/Utils.h"
#include "KittyMemory/MemoryPatch.h"
#include "Includes/HanzLog.h"
#include "Menu/Setup.h"

#define targetLibName OBFUSCATE("libil2cpp.so")

#include "Includes/Macros.h"

struct HanzToggle {
    const char *name;
    volatile bool value;
    HanzToggle(const char *n) : name(n), value(false) {}
    HanzToggle &operator=(bool v) { value = v; return *this; }
    operator bool() const { hanzMark(name); return value; }
};

HanzToggle FireToggle("Fire");
HanzToggle PrecisionToggle("Precision");
HanzToggle AmmoToggle("Ammo");
HanzToggle DamageToggle("Damage");
HanzToggle ReloadToggle("Reload");
HanzToggle ExplosiveToggle("Explosive");
HanzToggle SpToggle("SkillPoints");
HanzToggle LevelToggle("Level");
HanzToggle ExpToggle("Exp");
HanzToggle ScoreToggle("Score");
HanzToggle HeliToggle("Heli");
HanzToggle GhostToggle("Ghost");
HanzToggle ArmorToggle("Armor");
HanzToggle StaminaToggle("Stamina");
HanzToggle GemsToggle("Gems");
HanzToggle MoneyToggle("Money");
HanzToggle RemovePoliceToggle("RemovePolice");
HanzToggle RewardExpToggle("RewardExp");
HanzToggle GodToggle("God");
int SpeedValue = 0;
int JumpValue = 0;
HanzToggle NoShootToggle("NoShoot");
HanzToggle RicoToggle("Rico");
HanzToggle UnderwaterToggle("Underwater");
HanzToggle FriendsGodToggle("FriendsGod");
HanzToggle DriveUnderwaterToggle("DriveUnderwater");
HanzToggle PoliceStarsToggle("PoliceStars");
HanzToggle FeetToggle("Feet");
HanzToggle ShopFreeToggle("ShopFree");

static bool hanzItemIdToAscii(void *itemId, char *out, size_t outSize) {
    if (itemId == NULL || out == NULL || outSize < 2) return false;
    int32_t len = *reinterpret_cast<int32_t *>(reinterpret_cast<uint8_t *>(itemId) + 0x10);
    if (len <= 0 || len > 128) return false;
    const uint16_t *chars = reinterpret_cast<const uint16_t *>(reinterpret_cast<uint8_t *>(itemId) + 0x14);
    size_t n = (size_t) len;
    if (n >= outSize) n = outSize - 1;
    for (size_t i = 0; i < n; i++) {
        uint16_t c = chars[i];
        if (c >= 'A' && c <= 'Z') c = (uint16_t) (c + 32);
        out[i] = (c >= 32 && c < 127) ? (char) c : '?';
    }
    out[n] = '\0';
    return true;
}

static bool hanzItemIdContains(void *itemId, const char *needle) {
    if (itemId == NULL || needle == NULL) return false;
    int32_t len = *reinterpret_cast<int32_t *>(reinterpret_cast<uint8_t *>(itemId) + 0x10);
    if (len <= 0 || len > 128) return false;
    const uint16_t *chars = reinterpret_cast<const uint16_t *>(reinterpret_cast<uint8_t *>(itemId) + 0x14);
    size_t nlen = strlen(needle);
    if (nlen == 0 || (size_t) len < nlen) return false;
    for (int32_t i = 0; i <= len - (int32_t) nlen; i++) {
        bool match = true;
        for (size_t j = 0; j < nlen; j++) {
            uint16_t c = chars[i + (int32_t) j];
            char n = needle[j];
            if (c >= 'A' && c <= 'Z') c = (uint16_t) (c + 32);
            if (n >= 'A' && n <= 'Z') n = (char) (n + 32);
            if ((char) c != n) {
                match = false;
                break;
            }
        }
        if (match) return true;
    }
    return false;
}

static bool hanzItemIdStartsWith(void *itemId, const char *prefix) {
    if (itemId == NULL || prefix == NULL) return false;
    int32_t len = *reinterpret_cast<int32_t *>(reinterpret_cast<uint8_t *>(itemId) + 0x10);
    if (len <= 0 || len > 128) return false;
    const uint16_t *chars = reinterpret_cast<const uint16_t *>(reinterpret_cast<uint8_t *>(itemId) + 0x14);
    size_t plen = strlen(prefix);
    if (plen == 0 || (size_t) len < plen) return false;
    for (size_t i = 0; i < plen; i++) {
        uint16_t c = chars[i];
        char p = prefix[i];
        if (c >= 'A' && c <= 'Z') c = (uint16_t) (c + 32);
        if (p >= 'A' && p <= 'Z') p = (char) (p + 32);
        if ((char) c != p) return false;
    }
    return true;
}

static bool hanzItemIdIsCurrency(void *itemId) {
    return hanzItemIdStartsWith(itemId, "currency/");
}

static bool hanzItemIdIsStat(void *itemId) {
    return hanzItemIdStartsWith(itemId, "stat/");
}

static uint32_t hanzItemIdHash(void *itemId) {
    char buf[160];
    if (!hanzItemIdToAscii(itemId, buf, sizeof(buf))) return 0;
    uint32_t h = 2166136261u;
    for (size_t i = 0; buf[i] != '\0'; i++) {
        h ^= (uint8_t) buf[i];
        h *= 16777619u;
    }
    return h;
}

static void hanzLogItemIdOnce(const char *where, void *itemId) {
    static uint32_t seen[64];
    static volatile int seenCount = 0;
    uint32_t h = hanzItemIdHash(itemId);
    if (h == 0) return;
    if (where != NULL) {
        for (size_t i = 0; where[i] != '\0'; i++) {
            h ^= (uint8_t) where[i];
            h *= 16777619u;
        }
    }
    int count = seenCount;
    if (count > 64) count = 64;
    for (int i = 0; i < count; i++) {
        if (seen[i] == h) return;
    }
    int idx = __sync_fetch_and_add(&seenCount, 1);
    if (idx >= 64) return;
    seen[idx] = h;
    char buf[160];
    if (!hanzItemIdToAscii(itemId, buf, sizeof(buf))) return;
    hanzLog("STORAGE_ID %s id='%s'", where ? where : "?", buf);
}

static bool hanzResourceUnlimited(void *itemId) {
    if (itemId == NULL) return false;
    if (ShopFreeToggle.value && hanzItemIdIsCurrency(itemId)) {
        hanzMark("ShopFree");
        return true;
    }
    if (!hanzItemIdIsCurrency(itemId)) return false;
    if (MoneyToggle.value && (hanzItemIdContains(itemId, "money") ||
                              hanzItemIdContains(itemId, "cash") ||
                              hanzItemIdContains(itemId, "gold"))) {
        hanzMark("Money");
        return true;
    }
    if (GemsToggle.value && (hanzItemIdContains(itemId, "gem") ||
                             hanzItemIdContains(itemId, "coin") ||
                             hanzItemIdContains(itemId, "token"))) {
        hanzMark("Gems");
        return true;
    }
    if (SpToggle.value && hanzItemIdContains(itemId, "skill")) {
        hanzMark("SkillPoints");
        return true;
    }
    if (LevelToggle.value && (hanzItemIdContains(itemId, "level") ||
                              hanzItemIdContains(itemId, "lvl"))) {
        hanzMark("Level");
        return true;
    }
    if ((ExpToggle.value || RewardExpToggle.value) &&
        (hanzItemIdContains(itemId, "exp") || hanzItemIdContains(itemId, "xp"))) {
        hanzMark("Exp");
        return true;
    }
    return false;
}

float (*old_Fire)(void *instance);
float Fire(void *instance) {
    if (instance != NULL && FireToggle) return 999.999f;
    return old_Fire(instance);
}

float (*old_Precision)(void *instance);
float Precision(void *instance) {
    if (instance != NULL && PrecisionToggle) return 999999.999f;
    return old_Precision(instance);
}

int (*old_CartridgeAmmo)(void *instance);
int CartridgeAmmo(void *instance) {
    if (instance != NULL && AmmoToggle) return 999999999;
    return old_CartridgeAmmo(instance);
}

int (*old_AmmoCount)(void *instance);
int AmmoCount(void *instance) {
    if (instance != NULL && AmmoToggle) return 999999999;
    return old_AmmoCount(instance);
}

int (*old_MaxAmmo)(void *instance);
int MaxAmmo(void *instance) {
    if (instance != NULL && AmmoToggle) return 999999999;
    return old_MaxAmmo(instance);
}

int (*old_LoadedAmmo)(void *instance);
int LoadedAmmo(void *instance) {
    if (instance != NULL && AmmoToggle.value) {
        hanzMark("AmmoLoaded");
        return 999999999;
    }
    return old_LoadedAmmo(instance);
}

void (*old_SetCartridgeAmmo)(void *instance, int value);
void SetCartridgeAmmo(void *instance, int value) {
    if (instance != NULL && AmmoToggle.value) {
        hanzMark("AmmoSet");
        value = 999999999;
    }
    old_SetCartridgeAmmo(instance, value);
}

void (*old_SetAmmoCount)(void *instance, int value);
void SetAmmoCount(void *instance, int value) {
    if (instance != NULL && AmmoToggle.value) {
        hanzMark("AmmoCountSet");
        value = 999999999;
    }
    old_SetAmmoCount(instance, value);
}

int (*old_RangeCartridgeAmmo)(void *instance);
int RangeCartridgeAmmo(void *instance) {
    if (instance != NULL && AmmoToggle.value) {
        hanzMark("AmmoConfig");
        return 999999999;
    }
    return old_RangeCartridgeAmmo(instance);
}

void (*old_SetRangeCartridgeAmmo)(void *instance, int value);
void SetRangeCartridgeAmmo(void *instance, int value) {
    if (instance != NULL && AmmoToggle.value) {
        hanzMark("AmmoConfigSet");
        value = 999999999;
    }
    old_SetRangeCartridgeAmmo(instance, value);
}

bool (*old_DecreaseAmmo)(void *instance, int value);
bool DecreaseAmmo(void *instance, int value) {
    if (instance != NULL && AmmoToggle.value) {
        hanzMark("AmmoDec");
        return true;
    }
    return old_DecreaseAmmo(instance, value);
}

bool (*old_DecreaseAmmoKinetic)(void *instance, int value);
bool DecreaseAmmoKinetic(void *instance, int value) {
    if (instance != NULL && AmmoToggle.value) {
        hanzMark("AmmoDecKinetic");
        return true;
    }
    return old_DecreaseAmmoKinetic(instance, value);
}

int (*old_LoadedAmmoAbility)(void *instance);
int LoadedAmmoAbility(void *instance) {
    if (instance != NULL && AmmoToggle.value) {
        hanzMark("AmmoAbility");
        return 999999999;
    }
    return old_LoadedAmmoAbility(instance);
}

bool (*old_DecreaseAmmoAbility)(void *instance, int value);
bool DecreaseAmmoAbility(void *instance, int value) {
    if (instance != NULL && AmmoToggle.value) {
        hanzMark("AmmoAbilityDec");
        return true;
    }
    return old_DecreaseAmmoAbility(instance, value);
}

float (*old_Damage)(void *instance);
float Damage(void *instance) {
    if (instance != NULL && DamageToggle) return 989898989.0f;
    return old_Damage(instance);
}

float (*old_ReloadSpeed)(void *instance);
float ReloadSpeed(void *instance) {
    if (instance != NULL && ReloadToggle) return 999.999f;
    return old_ReloadSpeed(instance);
}

int (*old_ExplosiveChance)(void *instance);
int ExplosiveChance(void *instance) {
    if (instance != NULL && ExplosiveToggle) return 999999999;
    return old_ExplosiveChance(instance);
}

int (*old_SkillPoints)(void *instance);
int SkillPoints(void *instance) {
    if (instance != NULL && SpToggle) return 999999999;
    return old_SkillPoints(instance);
}

int (*old_Level)(void *instance);
int Level(void *instance) {
    if (instance != NULL && LevelToggle) return 999999999;
    return old_Level(instance);
}

int (*old_ExpLevel)(void *instance);
int ExpLevel(void *instance) {
    if (instance != NULL && LevelToggle) return 999999999;
    return old_ExpLevel(instance);
}

int (*old_RewardExp)(void *instance);
int RewardExp(void *instance) {
    if (instance != NULL && ExpToggle) return 999999999;
    return old_RewardExp(instance);
}

int (*old_RecordScore)(void *instance);
int RecordScore(void *instance) {
    if (instance != NULL && ScoreToggle) return 999999999;
    return old_RecordScore(instance);
}

int (*old_Gems)(void *instance);
int Gems(void *instance) {
    if (instance != NULL && GemsToggle) return 999999999;
    return old_Gems(instance);
}

int (*old_Money)(void *instance);
int Money(void *instance) {
    if (instance != NULL && MoneyToggle) return 999999999;
    return old_Money(instance);
}

bool (*old_NeedSpawnHeli)(void *instance, void *carForSpawn);
bool NeedSpawnHeli(void *instance, void *carForSpawn) {
    if (instance != NULL && HeliToggle) return false;
    return old_NeedSpawnHeli(instance, carForSpawn);
}

int (*old_NpcCount)(void *instance);
int NpcCount(void *instance) {
    if (instance != NULL && GhostToggle) return 9999999;
    return old_NpcCount(instance);
}

int (*old_PedestrianCount)(void *instance);
int PedestrianCount(void *instance) {
    if (instance != NULL && GhostToggle) return 9999999;
    return old_PedestrianCount(instance);
}

float (*old_PlayerArmor)(void *instance);
float PlayerArmor(void *instance) {
    if (instance != NULL && ArmorToggle) return 9999.0f;
    return old_PlayerArmor(instance);
}

float (*old_PlayerMaxArmor)(void *instance);
float PlayerMaxArmor(void *instance) {
    if (instance != NULL && ArmorToggle) return 9999.0f;
    return old_PlayerMaxArmor(instance);
}

void (*old_FreezeStamina)(void *instance, bool freeze);
void FreezeStamina(void *instance, bool freeze) {
    if (instance != NULL && StaminaToggle) freeze = true;
    return old_FreezeStamina(instance, freeze);
}

void (*old_ProcessStamina)(void *instance);
void ProcessStamina(void *instance) {
    old_ProcessStamina(instance);
    if (instance != NULL) {
        *((uint8_t *) instance + 0x2B9) = StaminaToggle ? 1 : 0;
    }
}

int (*old_PoliceNpcCount)(void *instance);
int PoliceNpcCount(void *instance) {
    if (instance != NULL && RemovePoliceToggle) return 9999999;
    return old_PoliceNpcCount(instance);
}

int (*old_PoliceHeliCount)(void *instance);
int PoliceHeliCount(void *instance) {
    if (instance != NULL && RemovePoliceToggle) return 9999999;
    return old_PoliceHeliCount(instance);
}

int (*old_CollectionExp)(void *instance);
int CollectionExp(void *instance) {
    if (instance != NULL && RewardExpToggle) return 999999999;
    return old_CollectionExp(instance);
}

int (*old_CollectionContainerExp)(void *instance);
int CollectionContainerExp(void *instance) {
    if (instance != NULL && RewardExpToggle) return 999999999;
    return old_CollectionContainerExp(instance);
}

bool (*old_PlayerGodMode)(void *instance);
bool PlayerGodMode(void *instance) {
    if (instance != NULL && GodToggle) return true;
    return old_PlayerGodMode(instance);
}

bool (*old_PlayerImmortal)(void *instance);
bool PlayerImmortal(void *instance) {
    if (instance != NULL && GodToggle) return true;
    return old_PlayerImmortal(instance);
}

void (*old_SetAdditionalSpeed)(void *instance, float value);
void SetAdditionalSpeed(void *instance, float value) {
    if (instance != NULL && SpeedValue > 0) {
        hanzMark("WalkSpeed");
        value = (float) SpeedValue;
    }
    return old_SetAdditionalSpeed(instance, value);
}

struct Vector3 {
    float x;
    float y;
    float z;
};

void (*old_OnJump)(void *instance, Vector3 *velocity);
void OnJump(void *instance, Vector3 *velocity) {
    if (instance != NULL && JumpValue > 0) {
        hanzMark("Jump");
        *((float *) ((uintptr_t) instance + 0xAC)) = (float) JumpValue;
        if (velocity != NULL) velocity->y = (float) JumpValue;
    }
    return old_OnJump(instance, velocity);
}

void (*old_SetAdditionalJumpForce)(void *instance, float value);
void SetAdditionalJumpForce(void *instance, float value) {
    if (instance != NULL && JumpValue > 0) {
        hanzMark("Jump");
        value = (float) JumpValue;
    }
    return old_SetAdditionalJumpForce(instance, value);
}

bool (*old_IsAvailableToShoot)(void *instance, void *weaponConfig);
bool IsAvailableToShoot(void *instance, void *weaponConfig) {
    if (instance != NULL && NoShootToggle) return false;
    return old_IsAvailableToShoot(instance, weaponConfig);
}

int (*old_CartridgeClipSize)(void *instance);
int CartridgeClipSize(void *instance) {
    if (instance != NULL && RicoToggle) return 256;
    return old_CartridgeClipSize(instance);
}

int (*old_TotalAmmo)(void *instance);
int TotalAmmo(void *instance) {
    if (instance != NULL && (RicoToggle || AmmoToggle.value)) {
        hanzMark("TotalAmmo");
        return 999999999;
    }
    return old_TotalAmmo(instance);
}

bool (*old_CanShootUnderwater)(void *instance);
bool CanShootUnderwater(void *instance) {
    if (instance != NULL && UnderwaterToggle) return true;
    return old_CanShootUnderwater(instance);
}

bool (*old_MateGodMode)(void *instance);
bool MateGodMode(void *instance) {
    if (instance != NULL && FriendsGodToggle) return true;
    return old_MateGodMode(instance);
}

bool (*old_DriveUnderwater)(void *instance);
bool DriveUnderwater(void *instance) {
    if (instance != NULL && DriveUnderwaterToggle) return true;
    return old_DriveUnderwater(instance);
}

int (*old_CriminalStars)(void *instance);
int CriminalStars(void *instance) {
    if (instance != NULL && PoliceStarsToggle) return 999999999;
    return old_CriminalStars(instance);
}

bool (*old_SkipAim)(void *instance);
bool SkipAim(void *instance) {
    if (instance != NULL && FeetToggle) return true;
    return old_SkipAim(instance);
}

int (*old_GetItemCount)(void *instance, void *itemId);
int GetItemCount(void *instance, void *itemId) {
    if (instance != NULL && hanzResourceUnlimited(itemId)) {
        hanzLogItemIdOnce("GetItemCount", itemId);
        return 999999999;
    }
    return old_GetItemCount(instance, itemId);
}

void (*old_SetItemCount)(void *instance, void *itemId, int newCount, void *track, bool forceSave);
void SetItemCount(void *instance, void *itemId, int newCount, void *track, bool forceSave) {
    if (instance != NULL && hanzResourceUnlimited(itemId)) {
        hanzLogItemIdOnce("SetItemCount", itemId);
        newCount = 999999999;
    }
    old_SetItemCount(instance, itemId, newCount, track, forceSave);
}

void (*old_ChangeItemCount)(void *instance, void *itemId, int amount, void *track, bool forceSave);
void ChangeItemCount(void *instance, void *itemId, int amount, void *track, bool forceSave) {
    if (instance != NULL && amount < 0 && hanzResourceUnlimited(itemId)) {
        hanzLogItemIdOnce("ChangeItemCount", itemId);
        amount = 0;
    }
    old_ChangeItemCount(instance, itemId, amount, track, forceSave);
}

bool (*old_IsItemBought)(void *instance, void *itemId);
bool IsItemBought(void *instance, void *itemId) {
    if (instance != NULL && itemId != NULL && ShopFreeToggle.value &&
        !hanzItemIdIsCurrency(itemId) && !hanzItemIdIsStat(itemId)) {
        hanzMark("ShopFree");
        hanzLogItemIdOnce("IsItemBought", itemId);
        return true;
    }
    return old_IsItemBought(instance, itemId);
}

bool (*old_IsItemUnlocked)(void *instance, void *itemId);
bool IsItemUnlocked(void *instance, void *itemId) {
    if (instance != NULL && itemId != NULL && ShopFreeToggle.value &&
        !hanzItemIdIsCurrency(itemId) && !hanzItemIdIsStat(itemId)) {
        hanzMark("ShopFree");
        hanzLogItemIdOnce("IsItemUnlocked", itemId);
        return true;
    }
    return old_IsItemUnlocked(instance, itemId);
}

static void hanzLogHookSymbols() {
    struct HanzHookSymbol {
        const char *name;
        void *addr;
    };
    HanzHookSymbol syms[] = {
        {"Fire", (void *) Fire},
        {"Precision", (void *) Precision},
        {"CartridgeAmmo", (void *) CartridgeAmmo},
        {"AmmoCount", (void *) AmmoCount},
        {"MaxAmmo", (void *) MaxAmmo},
        {"LoadedAmmo", (void *) LoadedAmmo},
        {"SetCartridgeAmmo", (void *) SetCartridgeAmmo},
        {"SetAmmoCount", (void *) SetAmmoCount},
        {"RangeCartridgeAmmo", (void *) RangeCartridgeAmmo},
        {"SetRangeCartridgeAmmo", (void *) SetRangeCartridgeAmmo},
        {"DecreaseAmmo", (void *) DecreaseAmmo},
        {"DecreaseAmmoKinetic", (void *) DecreaseAmmoKinetic},
        {"LoadedAmmoAbility", (void *) LoadedAmmoAbility},
        {"DecreaseAmmoAbility", (void *) DecreaseAmmoAbility},
        {"Damage", (void *) Damage},
        {"ReloadSpeed", (void *) ReloadSpeed},
        {"ExplosiveChance", (void *) ExplosiveChance},
        {"SkillPoints", (void *) SkillPoints},
        {"Level", (void *) Level},
        {"ExpLevel", (void *) ExpLevel},
        {"RewardExp", (void *) RewardExp},
        {"RecordScore", (void *) RecordScore},
        {"Gems", (void *) Gems},
        {"Money", (void *) Money},
        {"NeedSpawnHeli", (void *) NeedSpawnHeli},
        {"NpcCount", (void *) NpcCount},
        {"PedestrianCount", (void *) PedestrianCount},
        {"PlayerArmor", (void *) PlayerArmor},
        {"PlayerMaxArmor", (void *) PlayerMaxArmor},
        {"FreezeStamina", (void *) FreezeStamina},
        {"ProcessStamina", (void *) ProcessStamina},
        {"PoliceNpcCount", (void *) PoliceNpcCount},
        {"PoliceHeliCount", (void *) PoliceHeliCount},
        {"CollectionExp", (void *) CollectionExp},
        {"CollectionContainerExp", (void *) CollectionContainerExp},
        {"PlayerGodMode", (void *) PlayerGodMode},
        {"PlayerImmortal", (void *) PlayerImmortal},
        {"SetAdditionalSpeed", (void *) SetAdditionalSpeed},
        {"OnJump", (void *) OnJump},
        {"SetAdditionalJumpForce", (void *) SetAdditionalJumpForce},
        {"IsAvailableToShoot", (void *) IsAvailableToShoot},
        {"CartridgeClipSize", (void *) CartridgeClipSize},
        {"TotalAmmo", (void *) TotalAmmo},
        {"CanShootUnderwater", (void *) CanShootUnderwater},
        {"MateGodMode", (void *) MateGodMode},
        {"DriveUnderwater", (void *) DriveUnderwater},
        {"CriminalStars", (void *) CriminalStars},
        {"SkipAim", (void *) SkipAim},
        {"GetItemCount", (void *) GetItemCount},
        {"SetItemCount", (void *) SetItemCount},
        {"ChangeItemCount", (void *) ChangeItemCount},
        {"IsItemBought", (void *) IsItemBought},
        {"IsItemUnlocked", (void *) IsItemUnlocked},
    };

    for (size_t i = 0; i < sizeof(syms) / sizeof(syms[0]); i++) {
        hanzLog("FUNC %s %p", syms[i].name, syms[i].addr);
    }
}

void *hack_thread(void *) {
    hanzInitLog();
    hanzLog("HanzMod thread created build=%s %s", __DATE__, __TIME__);
    hanzLogHookSymbols();

    do {
        sleep(1);
    } while (!isLibraryLoaded(targetLibName));

    hanzRefreshLibs();
    hanzLog("TARGET loaded %s base=%p end=%p", (const char *) targetLibName,
            (void *) g_hanz_target_base, (void *) g_hanz_target_end);
    hanzLog("HOOKS_BEGIN");

#if defined(__aarch64__)
    HOOK_LIB("libil2cpp.so", "0x25AD3B4", Fire, old_Fire);
    HOOK_LIB("libil2cpp.so", "0x25AD3C4", Precision, old_Precision);
    HOOK_LIB("libil2cpp.so", "0x25AD464", CartridgeAmmo, old_CartridgeAmmo);
    HOOK_LIB("libil2cpp.so", "0x25AD49C", AmmoCount, old_AmmoCount);
    HOOK_LIB("libil2cpp.so", "0x23E2D14", MaxAmmo, old_MaxAmmo);
    HOOK_LIB("libil2cpp.so", "0x25BC174", LoadedAmmo, old_LoadedAmmo);
    HOOK_LIB("libil2cpp.so", "0x25AD480", SetCartridgeAmmo, old_SetCartridgeAmmo);
    HOOK_LIB("libil2cpp.so", "0x25AD4B8", SetAmmoCount, old_SetAmmoCount);
    HOOK_LIB("libil2cpp.so", "0x23E2D9C", RangeCartridgeAmmo, old_RangeCartridgeAmmo);
    HOOK_LIB("libil2cpp.so", "0x23E2DB8", SetRangeCartridgeAmmo, old_SetRangeCartridgeAmmo);
    HOOK_LIB("libil2cpp.so", "0x25B4258", DecreaseAmmo, old_DecreaseAmmo);
    HOOK_LIB("libil2cpp.so", "0x25B4034", DecreaseAmmoKinetic, old_DecreaseAmmoKinetic);
    HOOK_LIB("libil2cpp.so", "0x25A3500", LoadedAmmoAbility, old_LoadedAmmoAbility);
    HOOK_LIB("libil2cpp.so", "0x25A34F8", DecreaseAmmoAbility, old_DecreaseAmmoAbility);
    HOOK_LIB("libil2cpp.so", "0x25AD5F4", Damage, old_Damage);
    HOOK_LIB("libil2cpp.so", "0x25AD3E4", ReloadSpeed, old_ReloadSpeed);
    HOOK_LIB("libil2cpp.so", "0x25AD434", ExplosiveChance, old_ExplosiveChance);
    HOOK_LIB("libil2cpp.so", "0x284D79C", SkillPoints, old_SkillPoints);
    HOOK_LIB("libil2cpp.so", "0x284D754", Level, old_Level);
    HOOK_LIB("libil2cpp.so", "0x261ECD4", ExpLevel, old_ExpLevel);
    HOOK_LIB("libil2cpp.so", "0x25CE638", RewardExp, old_RewardExp);
    HOOK_LIB("libil2cpp.so", "0x2801B2C", RecordScore, old_RecordScore);
    HOOK_LIB("libil2cpp.so", "0x284D70C", Gems, old_Gems);
    HOOK_LIB("libil2cpp.so", "0x284D6C4", Money, old_Money);
    HOOK_LIB("libil2cpp.so", "0x259C0B0", NeedSpawnHeli, old_NeedSpawnHeli);
    HOOK_LIB("libil2cpp.so", "0x264A59C", NpcCount, old_NpcCount);
    HOOK_LIB("libil2cpp.so", "0x26292A4", PedestrianCount, old_PedestrianCount);
    HOOK_LIB("libil2cpp.so", "0x260E334", PlayerArmor, old_PlayerArmor);
    HOOK_LIB("libil2cpp.so", "0x260E350", PlayerMaxArmor, old_PlayerMaxArmor);
    HOOK_LIB("libil2cpp.so", "0x2610530", FreezeStamina, old_FreezeStamina);
    HOOK_LIB("libil2cpp.so", "0x2612820", ProcessStamina, old_ProcessStamina);
    HOOK_LIB("libil2cpp.so", "0x259BB14", PoliceNpcCount, old_PoliceNpcCount);
    HOOK_LIB("libil2cpp.so", "0x259C1E0", PoliceHeliCount, old_PoliceHeliCount);
    HOOK_LIB("libil2cpp.so", "0x24456BC", CollectionExp, old_CollectionExp);
    HOOK_LIB("libil2cpp.so", "0x244577C", CollectionContainerExp, old_CollectionContainerExp);
    HOOK_LIB("libil2cpp.so", "0x26C53FC", PlayerGodMode, old_PlayerGodMode);
    HOOK_LIB("libil2cpp.so", "0x261044C", PlayerImmortal, old_PlayerImmortal);
    HOOK_LIB("libil2cpp.so", "0x27A43BC", SetAdditionalSpeed, old_SetAdditionalSpeed);
    HOOK_LIB("libil2cpp.so", "0x27A50C8", OnJump, old_OnJump);
    HOOK_LIB("libil2cpp.so", "0x263D858", SetAdditionalJumpForce, old_SetAdditionalJumpForce);
    HOOK_LIB("libil2cpp.so", "0x26528BC", IsAvailableToShoot, old_IsAvailableToShoot);
    HOOK_LIB("libil2cpp.so", "0x25BA720", CartridgeClipSize, old_CartridgeClipSize);
    HOOK_LIB("libil2cpp.so", "0x25AFA1C", TotalAmmo, old_TotalAmmo);
    HOOK_LIB("libil2cpp.so", "0x25AD56C", CanShootUnderwater, old_CanShootUnderwater);
    HOOK_LIB("libil2cpp.so", "0x26C5428", MateGodMode, old_MateGodMode);
    HOOK_LIB("libil2cpp.so", "0x24821C4", DriveUnderwater, old_DriveUnderwater);
    HOOK_LIB("libil2cpp.so", "0x259A7C8", CriminalStars, old_CriminalStars);
    HOOK_LIB("libil2cpp.so", "0x25AD55C", SkipAim, old_SkipAim);
    HOOK_LIB("libil2cpp.so", "0x284BD24", GetItemCount, old_GetItemCount);
    HOOK_LIB("libil2cpp.so", "0x284B94C", SetItemCount, old_SetItemCount);
    HOOK_LIB("libil2cpp.so", "0x284C37C", ChangeItemCount, old_ChangeItemCount);
    HOOK_LIB("libil2cpp.so", "0x284BD0C", IsItemBought, old_IsItemBought);
    HOOK_LIB("libil2cpp.so", "0x284BE28", IsItemUnlocked, old_IsItemUnlocked);
    LOGI(OBFUSCATE("HanzMod hooks installed"));
    hanzLog("HOOKS_DONE");
#endif

    return NULL;
}

jobjectArray GetFeatureList(JNIEnv *env, jobject context) {
    jobjectArray ret;

    const char *features[] = {
        OBFUSCATE("VerticalTab__Weapons,Player,World,"),
        OBFUSCATE("TabAdd__0__Category_Weapons"),
        OBFUSCATE("TabAdd__0__0_Toggle_Rapid Fire"),
        OBFUSCATE("TabAdd__0__1_Toggle_Weapon Precision"),
        OBFUSCATE("TabAdd__0__2_Toggle_Unlimited Ammo"),
        OBFUSCATE("TabAdd__0__3_Toggle_One Hit Kill"),
        OBFUSCATE("TabAdd__0__4_Toggle_Fast Reload"),
        OBFUSCATE("TabAdd__0__5_Toggle_Explosive Ammo"),
        OBFUSCATE("TabAdd__0__23_Toggle_Shoot Underwater"),
        OBFUSCATE("TabAdd__0__27_Toggle_Shoot From Feet"),

        OBFUSCATE("TabAdd__1__Category_Player"),
        OBFUSCATE("TabAdd__1__6_Toggle_Infinite Skill Points"),
        OBFUSCATE("TabAdd__1__7_Toggle_Max Level"),
        OBFUSCATE("TabAdd__1__8_Toggle_Mission EXP"),
        OBFUSCATE("TabAdd__1__9_Toggle_Record Score"),
        OBFUSCATE("TabAdd__1__12_Toggle_Armor"),
        OBFUSCATE("TabAdd__1__13_Toggle_Frozen Stamina"),
        OBFUSCATE("TabAdd__1__14_Toggle_Gems"),
        OBFUSCATE("TabAdd__1__15_Toggle_Money"),
        OBFUSCATE("TabAdd__1__18_Toggle_God Mode"),
        OBFUSCATE("TabAdd__1__19_SeekBar_Walk Speed_0_200"),
        OBFUSCATE("TabAdd__1__20_SeekBar_Jump Height_0_100"),
        OBFUSCATE("TabAdd__1__22_Toggle_All Unlimited"),

        OBFUSCATE("TabAdd__2__Category_World"),
        OBFUSCATE("TabAdd__2__10_Toggle_No Helicopter"),
        OBFUSCATE("TabAdd__2__11_Toggle_Ghost City"),
        OBFUSCATE("TabAdd__2__16_Toggle_Remove Police"),
        OBFUSCATE("TabAdd__2__17_Toggle_Reward EXP"),
        OBFUSCATE("TabAdd__2__21_Toggle_Pedestrians Do Not Shoot"),
        OBFUSCATE("TabAdd__2__24_Toggle_Friends God Mode"),
        OBFUSCATE("TabAdd__2__25_Toggle_Drive Underwater"),
        OBFUSCATE("TabAdd__2__26_Toggle_Police Stars"),
        OBFUSCATE("TabAdd__2__28_Toggle_Free Shop (Unlock All)")
    };

    int Total_Feature = (sizeof(features) / sizeof(features[0]));
    ret = (jobjectArray) env->NewObjectArray(Total_Feature, env->FindClass(OBFUSCATE("java/lang/String")), env->NewStringUTF(""));

    for (int i = 0; i < Total_Feature; i++)
        env->SetObjectArrayElement(ret, i, env->NewStringUTF(features[i]));

    return ret;
}

void Changes(JNIEnv *env, jclass clazz, jobject obj,
             jint featNum, jstring featName, jint value,
             jboolean boolean, jstring str) {

    const char *featNameChars = env->GetStringUTFChars(featName, 0);
    hanzLog("FEATURE num=%d name=%s value=%d bool=%d", featNum,
            featNameChars ? featNameChars : "?", value, (int) boolean);
    LOGD(OBFUSCATE("HanzMod feature: %d - %s | Value: = %d | Bool: = %d"), featNum,
         featNameChars ? featNameChars : "?", value, boolean);
    if (featNameChars) env->ReleaseStringUTFChars(featName, featNameChars);

    switch (featNum) {
        case 0: FireToggle = boolean; break;
        case 1: PrecisionToggle = boolean; break;
        case 2: AmmoToggle = boolean; break;
        case 3: DamageToggle = boolean; break;
        case 4: ReloadToggle = boolean; break;
        case 5: ExplosiveToggle = boolean; break;
        case 6: SpToggle = boolean; break;
        case 7: LevelToggle = boolean; break;
        case 8: ExpToggle = boolean; break;
        case 9: ScoreToggle = boolean; break;
        case 10: HeliToggle = boolean; break;
        case 11: GhostToggle = boolean; break;
        case 12: ArmorToggle = boolean; break;
        case 13: StaminaToggle = boolean; break;
        case 14: GemsToggle = boolean; break;
        case 15: MoneyToggle = boolean; break;
        case 16: RemovePoliceToggle = boolean; break;
        case 17: RewardExpToggle = boolean; break;
        case 18: GodToggle = boolean; break;
        case 19: if (value >= 0) SpeedValue = value; break;
        case 20: if (value >= 0) JumpValue = value; break;
        case 21: NoShootToggle = boolean; break;
        case 22:
            RicoToggle = boolean;
            AmmoToggle = boolean;
            ReloadToggle = boolean;
            ExplosiveToggle = boolean;
            break;
        case 23: UnderwaterToggle = boolean; break;
        case 24: FriendsGodToggle = boolean; break;
        case 25: DriveUnderwaterToggle = boolean; break;
        case 26: PoliceStarsToggle = boolean; break;
        case 27: FeetToggle = boolean; break;
        case 28: ShopFreeToggle = boolean; break;
    }
    hanzLog("STATE fire=%d prec=%d ammo=%d dmg=%d reload=%d expl=%d sp=%d level=%d exp=%d score=%d "
            "heli=%d ghost=%d armor=%d stamina=%d gems=%d money=%d rmPolice=%d rewardExp=%d god=%d "
            "speed=%d jump=%d noShoot=%d rico=%d underwater=%d friendsGod=%d driveUnderwater=%d "
            "stars=%d feet=%d shopFree=%d",
            (int) FireToggle.value, (int) PrecisionToggle.value, (int) AmmoToggle.value,
            (int) DamageToggle.value, (int) ReloadToggle.value, (int) ExplosiveToggle.value,
            (int) SpToggle.value, (int) LevelToggle.value, (int) ExpToggle.value,
            (int) ScoreToggle.value, (int) HeliToggle.value, (int) GhostToggle.value,
            (int) ArmorToggle.value, (int) StaminaToggle.value, (int) GemsToggle.value,
            (int) MoneyToggle.value, (int) RemovePoliceToggle.value, (int) RewardExpToggle.value,
            (int) GodToggle.value, SpeedValue, JumpValue, (int) NoShootToggle.value,
            (int) RicoToggle.value, (int) UnderwaterToggle.value, (int) FriendsGodToggle.value,
            (int) DriveUnderwaterToggle.value, (int) PoliceStarsToggle.value, (int) FeetToggle.value,
            (int) ShopFreeToggle.value);
}

__attribute__((constructor))
void lib_main() {
    hanzInitLog();
    hanzLog("lib_main constructor target=%s", (const char *) targetLibName);
    pthread_t ptid;
    pthread_create(&ptid, NULL, hack_thread, NULL);
}

int RegisterMenu(JNIEnv *env) {
    JNINativeMethod methods[] = {
        {OBFUSCATE("Icon"), OBFUSCATE("()Ljava/lang/String;"), reinterpret_cast<void *>(Icon)},
        {OBFUSCATE("IconWebViewData"), OBFUSCATE("()Ljava/lang/String;"), reinterpret_cast<void *>(IconWebViewData)},
        {OBFUSCATE("IsGameLibLoaded"), OBFUSCATE("()Z"), reinterpret_cast<void *>(isGameLibLoaded)},
        {OBFUSCATE("Init"), OBFUSCATE("(Landroid/content/Context;Landroid/widget/TextView;Landroid/widget/TextView;)V"), reinterpret_cast<void *>(Init)},
        {OBFUSCATE("SettingsList"), OBFUSCATE("()[Ljava/lang/String;"), reinterpret_cast<void *>(SettingsList)},
        {OBFUSCATE("GetFeatureList"), OBFUSCATE("()[Ljava/lang/String;"), reinterpret_cast<void *>(GetFeatureList)},
    };

    jclass clazz = env->FindClass(OBFUSCATE("com/android/support/Menu"));
    if (!clazz) return JNI_ERR;
    if (env->RegisterNatives(clazz, methods, sizeof(methods) / sizeof(methods[0])) != 0) return JNI_ERR;
    return JNI_OK;
}

int RegisterPreferences(JNIEnv *env) {
    JNINativeMethod methods[] = {
        {OBFUSCATE("Changes"), OBFUSCATE("(Landroid/content/Context;ILjava/lang/String;IZLjava/lang/String;)V"), reinterpret_cast<void *>(Changes)},
    };
    jclass clazz = env->FindClass(OBFUSCATE("com/android/support/Preferences"));
    if (!clazz) return JNI_ERR;
    if (env->RegisterNatives(clazz, methods, sizeof(methods) / sizeof(methods[0])) != 0) return JNI_ERR;
    return JNI_OK;
}

int RegisterMain(JNIEnv *env) {
    JNINativeMethod methods[] = {
        {OBFUSCATE("CheckOverlayPermission"), OBFUSCATE("(Landroid/content/Context;)V"), reinterpret_cast<void *>(CheckOverlayPermission)},
    };
    jclass clazz = env->FindClass(OBFUSCATE("com/android/support/Main"));
    if (!clazz) return JNI_ERR;
    if (env->RegisterNatives(clazz, methods, sizeof(methods) / sizeof(methods[0])) != 0) return JNI_ERR;
    return JNI_OK;
}

extern "C"
JNIEXPORT jint JNICALL
JNI_OnLoad(JavaVM *vm, void *reserved) {
    JNIEnv *env;
    vm->GetEnv((void **) &env, JNI_VERSION_1_6);
    if (RegisterMenu(env) != JNI_OK) return JNI_ERR;
    if (RegisterPreferences(env) != JNI_OK) return JNI_ERR;
    if (RegisterMain(env) != JNI_OK) return JNI_ERR;
    return JNI_VERSION_1_6;
}
