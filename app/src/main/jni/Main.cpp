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
#include <math.h>
#include <time.h>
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
HanzToggle EspLineToggle("EspLine");
HanzToggle EspBoxToggle("EspBox");
HanzToggle EspHealthToggle("EspHealth");
HanzToggle EspSkeletonToggle("EspSkeleton");
HanzToggle AimbotNormalToggle("AimNormal");
HanzToggle AimbotFreeToggle("AimFree");
HanzToggle HomingToggle("Homing");
HanzToggle BulletExplosionToggle("BulletExplosion");
HanzToggle TargetVehiclesToggle("TargetVehicles");
volatile int FovValue = 150;
volatile int AimRangeValue = 50;
volatile int EspLineStartValue = 0;
volatile int BulletSpeedValue = 100;
static volatile int g_esp_screen_w = 0;
static volatile int g_esp_screen_h = 0;
static void hanzRememberWeaponControl(void *control);
static void *g_npc_manager;
static void *g_traffic_manager = NULL;
static void *g_smart_car_manager = NULL;
static void *g_smart_heli_manager = NULL;
static void *g_special_vehicle_manager = NULL;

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

static void hanzAmmoEnsureDefault(void *control, int minLoaded, bool reserveOnly);

int (*old_LoadedAmmo)(void *instance);
int LoadedAmmo(void *instance) {
    hanzRememberWeaponControl(instance);
    if (instance != NULL && AmmoToggle.value) {
        hanzAmmoEnsureDefault(instance, 1, false);
    }
    return old_LoadedAmmo(instance);
}

bool (*old_WeaponAvailableToShoot)(void *instance);
bool WeaponAvailableToShoot(void *instance) {
    if (instance != NULL && AmmoToggle.value) {
        hanzAmmoEnsureDefault(instance, 1, false);
    }
    return old_WeaponAvailableToShoot(instance);
}

bool (*old_StartReloading)(void *instance);
bool StartReloading(void *instance) {
    if (instance != NULL && AmmoToggle.value) {
        hanzAmmoEnsureDefault(instance, 1, true);
    }
    bool ok = old_StartReloading(instance);
    if (ok && instance != NULL && AmmoToggle.value) {
        hanzAmmoEnsureDefault(instance, 1, true);
    }
    return ok;
}

bool (*old_DecreaseAmmo)(void *instance, int value);
bool DecreaseAmmo(void *instance, int value) {
    if (instance != NULL && AmmoToggle.value) {
        hanzAmmoEnsureDefault(instance, value, false);
    }
    bool ok = old_DecreaseAmmo(instance, value);
    if (ok && instance != NULL && AmmoToggle.value) {
        hanzAmmoEnsureDefault(instance, 1, false);
    }
    return ok;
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
    if (instance != NULL && (ExplosiveToggle.value || BulletExplosionToggle.value)) return 999999999;
    return old_ExplosiveChance(instance);
}

int (*old_ExplosiveBulletType)(void *instance);
int ExplosiveBulletType(void *instance) {
    if (instance != NULL && BulletExplosionToggle.value) {
        hanzMark("BulletExplode");
        return 6;
    }
    return old_ExplosiveBulletType(instance);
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
    if (instance != NULL) g_npc_manager = instance;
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


struct HanzVec3 {
    float x;
    float y;
    float z;
};

static volatile uintptr_t g_hanz_il2cpp = 0;
static void *g_camera_manager = NULL;
static void *g_player_controls[16] = {0};
static int g_player_control_next = 0;
static volatile bool g_fire_held = false;
static int g_locked_target_id = 0;
static bool g_lock_valid = false;
static HanzVec3 g_locked_aim_world = {0.0f, 0.0f, 0.0f};
static float g_locked_screen_x = NAN;
static float g_locked_screen_y = NAN;
static bool g_locked_screen_valid = false;
static HanzVec3 g_camera_pos = {0.0f, 0.0f, 0.0f};

static const float HANZ_NAN = NAN;
static float g_esp_snapshot[2048] = {0};
static volatile uint32_t g_esp_seq = 0;

struct HanzProjectileSpeed {
    void *ptr;
    float startTime;
    float baseSpeed;
};

static HanzProjectileSpeed g_projectile_speed[64] = {};
static int g_projectile_speed_next = 0;

template <typename T>
static inline T hanz_fn(uint64_t offset) {
    return reinterpret_cast<T>((uintptr_t) g_hanz_il2cpp + (uintptr_t) offset);
}

static inline bool hanzPtrOk(void *p) {
    uintptr_t v = (uintptr_t) p;
    return v >= 0x10000ULL && v < 0x0001000000000000ULL && (v & 7u) == 0;
}

static bool hanzSeatsOccupied(void *seats, bool *known) {
    if (known) *known = false;
    if (!hanzPtrOk(seats)) return true;
    void *dict = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(seats) + 0x10);
    if (hanzPtrOk(dict)) {
        int count = *reinterpret_cast<int *>(reinterpret_cast<uint8_t *>(dict) + 0x20);
        if (count >= 0 && count <= 64) {
            if (known) *known = true;
            return count > 0;
        }
    }
    void *cache = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(seats) + 0x18);
    if (hanzPtrOk(cache)) {
        int size = *reinterpret_cast<int *>(reinterpret_cast<uint8_t *>(cache) + 0x18);
        if (size >= 0 && size <= 64) {
            if (known) *known = true;
            return size > 0;
        }
    }
    return true;
}

static bool hanzSeatsOccupiedEither(void *seatsA, void *seatsB, bool *known) {
    if (known) *known = false;
    bool knownA = false;
    bool knownB = false;
    bool occupiedA = hanzSeatsOccupied(seatsA, &knownA);
    bool occupiedB = hanzSeatsOccupied(seatsB, &knownB);
    if ((knownA && occupiedA) || (knownB && occupiedB)) {
        if (known) *known = true;
        return true;
    }
    if (knownA || knownB) {
        if (known) *known = true;
        return false;
    }
    return true;
}

static const int HANZ_AMMO_TOP = 999999;
static const int HANZ_AMMO_LOW = 1000;

static void hanzAmmoEnsureDefault(void *control, int minLoaded, bool reserveOnly) {
    if (!AmmoToggle.value || g_hanz_il2cpp == 0 || !hanzPtrOk(control)) return;
    void *resultingWeapon = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(control) + 0x130);
    if (!hanzPtrOk(resultingWeapon)) return;
    int reserve = hanz_fn<int (*)(void *)>(0x25AD464ULL)(resultingWeapon);
    int loaded = hanz_fn<int (*)(void *)>(0x25AD49CULL)(resultingWeapon);
    bool changed = false;
    if (reserve < HANZ_AMMO_LOW) {
        hanz_fn<void (*)(void *, int)>(0x25AD480ULL)(resultingWeapon, HANZ_AMMO_TOP);
        changed = true;
    }
    if (!reserveOnly && (loaded < HANZ_AMMO_LOW || loaded < minLoaded)) {
        hanz_fn<void (*)(void *, int)>(0x25AD4B8ULL)(resultingWeapon, HANZ_AMMO_TOP);
        changed = true;
    }
    if (changed) hanzMark("AmmoRefill");
}

static inline bool hanzFinite(float v) {
    return v == v && v > -1000000000.0f && v < 1000000000.0f;
}

static inline bool hanzUnityObjAlive(void *obj) {
    if (!hanzPtrOk(obj)) return false;
    void *cached = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(obj) + 0x10);
    return hanzPtrOk(cached);
}

static inline HanzVec3 hanzTransformPos(void *transform) {
    if (!hanzUnityObjAlive(transform) || g_hanz_il2cpp == 0) return {0.0f, 0.0f, 0.0f};
    HanzVec3 p = hanz_fn<HanzVec3 (*)(void *)>(0x49B1484ULL)(transform);
    if (!hanzFinite(p.x) || !hanzFinite(p.y) || !hanzFinite(p.z)) return {0.0f, 0.0f, 0.0f};
    return p;
}

static inline bool hanzProjectScreen(void *cam, HanzVec3 world, float screenH, HanzVec3 *out) {
    if (!hanzUnityObjAlive(cam) || out == NULL || g_hanz_il2cpp == 0) return false;
    HanzVec3 s = hanz_fn<HanzVec3 (*)(void *, HanzVec3)>(0x26FA8C0ULL)(cam, world);
    if (!hanzFinite(s.x) || !hanzFinite(s.y) || !hanzFinite(s.z) || s.z <= 0.05f) return false;
    out->x = s.x;
    out->y = screenH - s.y;
    out->z = s.z;
    return true;
}

static void hanzRememberWeaponControl(void *control) {
    if (!hanzPtrOk(control)) return;
    void *cam = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(control) + 0xD0);
    if (hanzPtrOk(cam)) g_camera_manager = cam;
    for (int i = 0; i < 16; i++) {
        if (g_player_controls[i] == control) return;
    }
    g_player_controls[g_player_control_next & 15] = control;
    g_player_control_next++;
}

static bool hanzIsPlayerReceiver(void *receiver) {
    if (!hanzPtrOk(receiver)) return false;
    for (int i = 0; i < 16; i++) {
        if (g_player_controls[i] == receiver) return true;
    }
    return false;
}

static inline void *hanzGetBone(void *presenter, int bone) {
    if (!hanzUnityObjAlive(presenter) || g_hanz_il2cpp == 0) return NULL;
    void *helper = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(presenter) + 0x20);
    if (!hanzPtrOk(helper)) return NULL;
    return hanz_fn<void *(*)(void *, int)>(0x2637F68ULL)(presenter, bone);
}

static void *hanzFindContainer(void *manager, int id) {
    if (!hanzPtrOk(manager)) return NULL;
    void *dict = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(manager) + 0x28);
    if (!hanzPtrOk(dict)) return NULL;
    void *entries = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(dict) + 0x18);
    int count = *reinterpret_cast<int *>(reinterpret_cast<uint8_t *>(dict) + 0x20);
    if (!hanzPtrOk(entries) || count <= 0 || count > 8192) return NULL;
    int len = *reinterpret_cast<int *>(reinterpret_cast<uint8_t *>(entries) + 0x18);
    if (len <= 0 || len > 8192) return NULL;
    if (count > len) count = len;
    uint8_t *data = reinterpret_cast<uint8_t *>(entries) + 0x20;
    for (int i = 0; i < count; i++) {
        uint8_t *entry = data + (size_t) i * 0x18;
        int hash = *reinterpret_cast<int *>(entry);
        if (hash < 0) continue;
        int key = *reinterpret_cast<int *>(entry + 0x8);
        if (key != id) continue;
        void *value = *reinterpret_cast<void **>(entry + 0x10);
        if (hanzPtrOk(value)) return value;
    }
    return NULL;
}

static void hanzWriteSnapshot(float *snap) {
    __atomic_add_fetch(&g_esp_seq, 1, __ATOMIC_RELEASE);
    memcpy(g_esp_snapshot, snap, sizeof(g_esp_snapshot));
    __atomic_add_fetch(&g_esp_seq, 1, __ATOMIC_RELEASE);
}

static void hanzUpdateGameState();

static void hanzPublishEmpty(int sw, int sh, int mode, int flags, bool lockValid, float lockX, float lockY, int lockId) {
    float snap[2048];
    memset(snap, 0, sizeof(snap));
    snap[0] = 0.0f;
    snap[1] = (float) FovValue;
    snap[2] = (float) mode;
    snap[3] = hanzFinite(lockX) ? lockX : HANZ_NAN;
    snap[4] = hanzFinite(lockY) ? lockY : HANZ_NAN;
    snap[5] = lockValid ? 1.0f : 0.0f;
    snap[6] = (float) sw;
    snap[7] = (float) sh;
    snap[8] = (float) flags;
    snap[9] = (float) lockId;
    snap[10] = (float) EspLineStartValue;
    hanzWriteSnapshot(snap);
}

bool (*old_InputChangedBase)(void *instance, bool state);
void InputChangedBase(void *instance, bool state) {
    hanzRememberWeaponControl(instance);
    g_fire_held = state;
    old_InputChangedBase(instance, state);
    if (state) hanzUpdateGameState();
}

bool (*old_InputChangedKinetic)(void *instance, bool state);
void InputChangedKinetic(void *instance, bool state) {
    hanzRememberWeaponControl(instance);
    g_fire_held = state;
    old_InputChangedKinetic(instance, state);
    if (state) hanzUpdateGameState();
}

bool (*old_InputChangedGrenade)(void *instance, bool state);
void InputChangedGrenade(void *instance, bool state) {
    hanzRememberWeaponControl(instance);
    g_fire_held = state;
    old_InputChangedGrenade(instance, state);
    if (state) hanzUpdateGameState();
}

HanzVec3 (*old_GetCameraUseDirection)(void *instance, void *muzzle);
HanzVec3 GetCameraUseDirection(void *instance, void *muzzle) {
    hanzRememberWeaponControl(instance);
    HanzVec3 dir = old_GetCameraUseDirection(instance, muzzle);
    if (g_fire_held) hanzUpdateGameState();
    int mode = AimbotFreeToggle.value ? 2 : (AimbotNormalToggle.value ? 1 : 0);
    if (mode != 0 && g_fire_held && g_lock_valid && g_locked_target_id != 0) {
        HanzVec3 origin = g_camera_pos;
        if (hanzUnityObjAlive(muzzle)) {
            HanzVec3 mp = hanzTransformPos(muzzle);
            if (hanzFinite(mp.x) && hanzFinite(mp.y) && hanzFinite(mp.z) &&
                (mp.x != 0.0f || mp.y != 0.0f || mp.z != 0.0f)) {
                origin = mp;
            }
        }
        HanzVec3 d = {
            g_locked_aim_world.x - origin.x,
            g_locked_aim_world.y - origin.y,
            g_locked_aim_world.z - origin.z
        };
        float len = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
        if (len > 0.05f) {
            hanzMark("AimSilent");
            return {d.x / len, d.y / len, d.z / len};
        }
    }
    return dir;
}

static float hanzProjectileBaseSpeed(void *projectile, float currentSpeed) {
    float startTime = *reinterpret_cast<float *>(reinterpret_cast<uint8_t *>(projectile) + 0x54);
    if (!hanzFinite(startTime)) startTime = 0.0f;
    int reuse = -1;
    int empty = -1;
    for (int i = 0; i < 64; i++) {
        if (g_projectile_speed[i].ptr == projectile) {
            if (fabsf(g_projectile_speed[i].startTime - startTime) < 0.001f &&
                g_projectile_speed[i].baseSpeed > 0.01f) {
                return g_projectile_speed[i].baseSpeed;
            }
            reuse = i;
            break;
        }
        if (empty < 0 && g_projectile_speed[i].ptr == NULL) empty = i;
    }
    int idx = reuse >= 0 ? reuse : (empty >= 0 ? empty : (g_projectile_speed_next++ & 63));
    g_projectile_speed[idx].ptr = projectile;
    g_projectile_speed[idx].startTime = startTime;
    g_projectile_speed[idx].baseSpeed = currentSpeed;
    return currentSpeed;
}

static void hanzSteerProjectile(void *projectile) {
    bool wantSpeed = BulletSpeedValue != 100;
    bool wantHoming = HomingToggle.value && g_lock_valid && g_locked_target_id != 0;
    bool wantExplosion = BulletExplosionToggle.value;
    if (!wantSpeed && !wantHoming && !wantExplosion) return;
    if (!hanzUnityObjAlive(projectile) || g_hanz_il2cpp == 0) return;
    void *receiver = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(projectile) + 0x58);
    if (!hanzIsPlayerReceiver(receiver)) return;

    if (wantExplosion) {
        *reinterpret_cast<int32_t *>(reinterpret_cast<uint8_t *>(projectile) + 0x30) = 6;
    }
    if (!wantSpeed && !wantHoming) return;

    void *rb = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(projectile) + 0x28);
    if (!hanzUnityObjAlive(rb)) return;
    HanzVec3 vel = hanz_fn<HanzVec3 (*)(void *)>(0x4A40100ULL)(rb);
    float currentSpeed = sqrtf(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z);
    if (!hanzFinite(currentSpeed)) return;
    float baseSpeed = hanzProjectileBaseSpeed(projectile, currentSpeed > 0.01f ? currentSpeed : 1.0f);
    float scale = (float) BulletSpeedValue / 100.0f;
    if (!hanzFinite(scale) || scale <= 0.0f) scale = 1.0f;
    if (scale < 0.01f) scale = 0.01f;
    if (scale > 10.0f) scale = 10.0f;
    float targetSpeed = baseSpeed * scale;
    if (!hanzFinite(targetSpeed) || targetSpeed < 0.05f) targetSpeed = 0.05f;
    if (targetSpeed > 5000.0f) targetSpeed = 5000.0f;

    if (wantHoming) {
        HanzVec3 pos = hanz_fn<HanzVec3 (*)(void *)>(0x4A3D900ULL)(rb);
        if (hanzFinite(pos.x) && hanzFinite(pos.y) && hanzFinite(pos.z)) {
            HanzVec3 d = {
                g_locked_aim_world.x - pos.x,
                g_locked_aim_world.y - pos.y,
                g_locked_aim_world.z - pos.z
            };
            float len = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
            if (len >= 0.05f && len <= 5000.0f) {
                HanzVec3 nv = {d.x * targetSpeed / len, d.y * targetSpeed / len, d.z * targetSpeed / len};
                hanz_fn<void (*)(void *, HanzVec3)>(0x4A40104ULL)(rb, nv);
                hanzMark("Homing");
                return;
            }
        }
    }

    if (wantSpeed && currentSpeed > 0.001f) {
        float k = targetSpeed / currentSpeed;
        HanzVec3 nv = {vel.x * k, vel.y * k, vel.z * k};
        hanz_fn<void (*)(void *, HanzVec3)>(0x4A40104ULL)(rb, nv);
        hanzMark("BulletSpeed");
    }
}

void (*old_ProjectileFixed)(void *instance);
void ProjectileFixed(void *instance) {
    old_ProjectileFixed(instance);
    hanzSteerProjectile(instance);
}

void (*old_HomingProjectileFixed)(void *instance);
void HomingProjectileFixed(void *instance) {
    old_HomingProjectileFixed(instance);
    hanzSteerProjectile(instance);
}

static const int HANZ_VEHICLE_TAG = 0x40000000;

struct HanzTargetInfo {
    int id;
    void *transform;
    void *presenter;
    HanzVec3 headWorld;
    HanzVec3 feetWorld;
    float headX;
    float headY;
    float feetX;
    float feetY;
    float dist;
    float health;
    bool isVehicle;
    bool alive;
    bool headOk;
    bool feetOk;
    bool onScreen;
};

static inline bool hanzOnScreen(float x, float y, float sw, float sh) {
    if (!hanzFinite(x) || !hanzFinite(y)) return false;
    return x > -160.0f && x < sw + 160.0f && y > -160.0f && y < sh + 160.0f;
}

static void hanzUpdateGameState() {
    struct timespec nowTs;
    clock_gettime(CLOCK_MONOTONIC, &nowTs);
    static uint64_t lastNs = 0;
    static uint64_t lastDiagNs = 0;
    uint64_t nowNs = (uint64_t) nowTs.tv_sec * 1000000000ULL + (uint64_t) nowTs.tv_nsec;
    if (lastNs != 0 && nowNs - lastNs < 30000000ULL) return;
    lastNs = nowNs;
    bool diag = lastDiagNs == 0 || nowNs - lastDiagNs > 3000000000ULL;

    int sw = g_esp_screen_w;
    int sh = g_esp_screen_h;
    int mode = AimbotFreeToggle.value ? 2 : (AimbotNormalToggle.value ? 1 : 0);
    bool anyEsp = EspLineToggle.value || EspBoxToggle.value || EspHealthToggle.value || EspSkeletonToggle.value;
    bool anyAim = mode != 0;

    int flags = 0;
    if (EspLineToggle.value) flags |= 1;
    if (EspBoxToggle.value) flags |= 2;
    if (EspHealthToggle.value) flags |= 4;
    if (EspSkeletonToggle.value) flags |= 8;
    if (mode == 1) flags |= 16;
    if (mode == 2) flags |= 32;
    if (HomingToggle.value) flags |= 64;
    if (BulletExplosionToggle.value) flags |= 128;

    if (mode == 0) {
        g_lock_valid = false;
        g_locked_target_id = 0;
        g_locked_screen_valid = false;
    }
    if (!anyEsp && !anyAim) {
        hanzPublishEmpty(sw, sh, mode, flags, false, HANZ_NAN, HANZ_NAN, 0);
        return;
    }

    void *manager = g_npc_manager;
    void *cam = g_camera_manager;
    if (!hanzPtrOk(cam) && hanzPtrOk(g_player_controls[0])) {
        void *c = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(g_player_controls[0]) + 0xD0);
        if (hanzPtrOk(c)) {
            g_camera_manager = c;
            cam = c;
        }
    }
    if (!hanzPtrOk(manager) || !hanzUnityObjAlive(manager) || !hanzUnityObjAlive(cam)) {
        if (diag) {
            lastDiagNs = nowNs;
            hanzLog("UPDATE_SKIP reason=manager cam=%p manager=%p", cam, manager);
        }
        hanzPublishEmpty(sw, sh, mode, flags, g_lock_valid && g_locked_screen_valid,
                         g_locked_screen_x, g_locked_screen_y, g_locked_target_id);
        return;
    }

    if (g_hanz_il2cpp == 0) return;
    HanzVec3 camPos = hanz_fn<HanzVec3 (*)(void *)>(0x26FB168ULL)(cam);
    if (hanzFinite(camPos.x) && hanzFinite(camPos.y) && hanzFinite(camPos.z)) {
        g_camera_pos = camPos;
    } else {
        camPos = g_camera_pos;
    }

    void *list = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(manager) + 0x190);
    if (!hanzPtrOk(list)) {
        if (diag) {
            lastDiagNs = nowNs;
            hanzLog("UPDATE_SKIP reason=list list=%p", list);
        }
        hanzPublishEmpty(sw, sh, mode, flags, false, HANZ_NAN, HANZ_NAN, 0);
        return;
    }
    void *items = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(list) + 0x10);
    int size = *reinterpret_cast<int *>(reinterpret_cast<uint8_t *>(list) + 0x18);
    if (!hanzPtrOk(items) || size <= 0) {
        if (diag) {
            lastDiagNs = nowNs;
            hanzLog("UPDATE_SKIP reason=items items=%p size=%d", items, size);
        }
        g_lock_valid = false;
        g_locked_target_id = 0;
        g_locked_screen_valid = false;
        hanzPublishEmpty(sw, sh, mode, flags, false, HANZ_NAN, HANZ_NAN, 0);
        return;
    }
    int arrLen = *reinterpret_cast<int *>(reinterpret_cast<uint8_t *>(items) + 0x18);
    if (arrLen <= 0) arrLen = 0;
    if (size > arrLen) size = arrLen;
    if (size > 128) size = 128;
    uint8_t *data = reinterpret_cast<uint8_t *>(items) + 0x20;

    int playerId = 0;
    void *playerTransform = NULL;
    void *playerManager = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(manager) + 0xD0);
    if (hanzPtrOk(playerManager)) {
        int pid = hanz_fn<int (*)(void *)>(0x260FF04ULL)(playerManager);
        if (pid > 0) playerId = pid;
        void *pt = hanz_fn<void *(*)(void *)>(0x260BFC4ULL)(playerManager);
        if (hanzUnityObjAlive(pt)) playerTransform = pt;
    }

    HanzTargetInfo targets[96];
    int targetCount = 0;
    int skippedSelf = 0;
    int vehicleCount = 0;
    int vehicleEmptySkipped = 0;
    float projH = sh > 0 ? (float) sh : 1080.0f;
    float checkW = sw > 0 ? (float) sw : 1920.0f;
    float checkH = sh > 0 ? (float) sh : 1080.0f;

    auto hanzScanVehicleTargets = [&]() {
        if (!TargetVehiclesToggle.value) return;
        if (g_traffic_manager != NULL && !hanzUnityObjAlive(g_traffic_manager)) g_traffic_manager = NULL;
        if (g_smart_car_manager != NULL && !hanzUnityObjAlive(g_smart_car_manager)) g_smart_car_manager = NULL;
        if (g_smart_heli_manager != NULL && !hanzUnityObjAlive(g_smart_heli_manager)) g_smart_heli_manager = NULL;
        if (g_special_vehicle_manager != NULL && !hanzUnityObjAlive(g_special_vehicle_manager)) g_special_vehicle_manager = NULL;

        struct HanzVehicleManagerSpec {
            void *manager;
            int listOffset;
            int statusOffset;
            int presenterOffset;
            int npcPresentersOffset;
            bool isHeli;
        };
        HanzVehicleManagerSpec vehicleManagers[4] = {
            {g_traffic_manager, 0x20, 0x88, 0x98, 0x58, false},
            {g_smart_car_manager, 0x28, 0x10, 0x18, 0x48, false},
            {g_smart_heli_manager, 0x20, 0x10, 0x18, 0x50, true},
            {g_special_vehicle_manager, 0x28, 0x10, 0x18, -1, false}
        };
        for (int m = 0; m < 4 && targetCount < 96; m++) {
            void *vehicleManager = vehicleManagers[m].manager;
            if (!hanzPtrOk(vehicleManager) || !hanzUnityObjAlive(vehicleManager)) continue;
            void *vehicleList = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(vehicleManager) + vehicleManagers[m].listOffset);
            if (!hanzPtrOk(vehicleList)) continue;
            void *vehicleItems = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(vehicleList) + 0x10);
            int vehicleSize = *reinterpret_cast<int *>(reinterpret_cast<uint8_t *>(vehicleList) + 0x18);
            if (!hanzPtrOk(vehicleItems) || vehicleSize <= 0) continue;
            int vehicleArrLen = *reinterpret_cast<int *>(reinterpret_cast<uint8_t *>(vehicleItems) + 0x18);
            if (vehicleArrLen <= 0) continue;
            if (vehicleSize > vehicleArrLen) vehicleSize = vehicleArrLen;
            if (vehicleSize > 128) vehicleSize = 128;
            uint8_t *vehicleData = reinterpret_cast<uint8_t *>(vehicleItems) + 0x20;
            for (int i = 0; i < vehicleSize && targetCount < 96; i++) {
                void *container = *reinterpret_cast<void **>(vehicleData + (size_t) i * 8);
                if (!hanzPtrOk(container)) continue;
                void *status = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(container) + vehicleManagers[m].statusOffset);
                void *presenter = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(container) + vehicleManagers[m].presenterOffset);
                if (!hanzPtrOk(status) || !hanzPtrOk(presenter) || !hanzUnityObjAlive(presenter)) continue;

                float hp = *reinterpret_cast<float *>(reinterpret_cast<uint8_t *>(status) + 0x9C);
                if (!hanzFinite(hp) || hp <= 0.01f) continue;
                void *seats = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(status) + 0x90);
                void *npcPresenters = NULL;
                if (vehicleManagers[m].npcPresentersOffset >= 0) {
                    npcPresenters = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(container) +
                                                              vehicleManagers[m].npcPresentersOffset);
                }
                bool occupancyKnown = false;
                bool occupied = hanzSeatsOccupiedEither(seats, npcPresenters, &occupancyKnown);
                if (occupancyKnown && !occupied) {
                    vehicleEmptySkipped++;
                    continue;
                }

                HanzVec3 feetWorld = hanz_fn<HanzVec3 (*)(void *)>(0x2482AC4ULL)(presenter);
                if (!hanzFinite(feetWorld.x) || !hanzFinite(feetWorld.y) || !hanzFinite(feetWorld.z)) {
                    feetWorld = *reinterpret_cast<HanzVec3 *>(reinterpret_cast<uint8_t *>(status) + 0x60);
                }
                if (!hanzFinite(feetWorld.x) || !hanzFinite(feetWorld.y) || !hanzFinite(feetWorld.z)) continue;
                float vehicleHeight = vehicleManagers[m].isHeli ? 2.0f : 1.3f;
                HanzVec3 headWorld = {feetWorld.x, feetWorld.y + vehicleHeight, feetWorld.z};

                HanzVec3 shv = {HANZ_NAN, HANZ_NAN, 0.0f};
                HanzVec3 sfv = {HANZ_NAN, HANZ_NAN, 0.0f};
                bool headOk = hanzProjectScreen(cam, headWorld, projH, &shv);
                bool feetOk = hanzProjectScreen(cam, feetWorld, projH, &sfv);
                if (!headOk && !feetOk) continue;

                int vehicleId = *reinterpret_cast<int *>(reinterpret_cast<uint8_t *>(status) + 0x98);
                if (vehicleId <= 0) vehicleId = hanz_fn<int (*)(void *)>(0x2482590ULL)(presenter);
                if (vehicleId <= 0) continue;
                float maxHp = hanz_fn<float (*)(void *)>(0x248406CULL)(status);
                if (!hanzFinite(maxHp) || maxHp <= 0.1f) maxHp = hp;
                float health = hp / maxHp;
                if (health < 0.0f) health = 0.0f;
                if (health > 1.0f) health = 1.0f;

                float dx = headWorld.x - camPos.x;
                float dy = headWorld.y - camPos.y;
                float dz = headWorld.z - camPos.z;
                float dist = sqrtf(dx * dx + dy * dy + dz * dz);

                HanzTargetInfo &t = targets[targetCount++];
                t.id = HANZ_VEHICLE_TAG | (vehicleId & 0x3FFFFFFF);
                t.transform = NULL;
                t.presenter = presenter;
                t.headWorld = headWorld;
                t.feetWorld = feetWorld;
                t.headX = shv.x;
                t.headY = shv.y;
                t.feetX = sfv.x;
                t.feetY = sfv.y;
                t.dist = dist;
                t.health = health;
                t.isVehicle = true;
                t.alive = true;
                t.headOk = headOk;
                t.feetOk = feetOk;
                t.onScreen = headOk && feetOk && hanzOnScreen(shv.x, shv.y, checkW, checkH) &&
                             hanzOnScreen(sfv.x, sfv.y, checkW, checkH);
                vehicleCount++;
            }
        }
    };

    for (int i = 0; i < size && targetCount < 64; i++) {
        uint8_t *entry = data + (size_t) i * 0x28;
        int id = *reinterpret_cast<int *>(entry);
        void *transform = *reinterpret_cast<void **>(entry + 0x8);
        if (id <= 0 || !hanzUnityObjAlive(transform)) continue;
        if ((playerId > 0 && id == playerId) || (playerTransform != NULL && transform == playerTransform)) {
            skippedSelf++;
            continue;
        }
        HanzVec3 pos = hanzTransformPos(transform);
        if (!hanzFinite(pos.x) || !hanzFinite(pos.y) || !hanzFinite(pos.z)) continue;

        void *container = hanzFindContainer(manager, id);
        void *status = NULL;
        void *presenter = NULL;
        float health = 1.0f;
        bool alive = true;
        if (hanzPtrOk(container)) {
            presenter = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(container) + 0x58);
            status = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(container) + 0x68);
            if (hanzPtrOk(status)) {
                bool dead = *reinterpret_cast<uint8_t *>(reinterpret_cast<uint8_t *>(status) + 0x30) != 0;
                float hp = *reinterpret_cast<float *>(reinterpret_cast<uint8_t *>(status) + 0x28);
                if (!hanzFinite(hp)) hp = 0.0f;
                alive = !dead && hp > 0.01f;
                if (!alive) continue;
                float maxHp = 100.0f;
                void *info = *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(status) + 0x18);
                if (hanzPtrOk(info)) {
                    float mh = *reinterpret_cast<float *>(reinterpret_cast<uint8_t *>(info) + 0x44);
                    if (hanzFinite(mh) && mh > 0.1f) maxHp = mh;
                }
                health = hp / maxHp;
                if (health < 0.0f) health = 0.0f;
                if (health > 1.0f) health = 1.0f;
            }
        }

        HanzVec3 headWorld = {pos.x, pos.y + 1.70f, pos.z};
        HanzVec3 feetWorld = pos;
        if (hanzUnityObjAlive(presenter)) {
            void *headT = hanzGetBone(presenter, 10);
            if (hanzUnityObjAlive(headT)) {
                HanzVec3 hp = hanzTransformPos(headT);
                if (hanzFinite(hp.x) && hanzFinite(hp.y) && hanzFinite(hp.z) &&
                    (hp.x != 0.0f || hp.y != 0.0f || hp.z != 0.0f)) {
                    headWorld.x = hp.x;
                    headWorld.y = hp.y + 0.10f;
                    headWorld.z = hp.z;
                }
            }
            void *lf = hanzGetBone(presenter, 5);
            void *rf = hanzGetBone(presenter, 6);
            bool lfOk = hanzUnityObjAlive(lf);
            bool rfOk = hanzUnityObjAlive(rf);
            if (lfOk || rfOk) {
                HanzVec3 lp = lfOk ? hanzTransformPos(lf) : HanzVec3{0.0f, 0.0f, 0.0f};
                HanzVec3 rp = rfOk ? hanzTransformPos(rf) : HanzVec3{0.0f, 0.0f, 0.0f};
                if (lfOk && rfOk) {
                    feetWorld.x = (lp.x + rp.x) * 0.5f;
                    feetWorld.y = (lp.y + rp.y) * 0.5f;
                    feetWorld.z = (lp.z + rp.z) * 0.5f;
                } else if (lfOk) {
                    feetWorld = lp;
                } else {
                    feetWorld = rp;
                }
            }
        }

        HanzVec3 shv = {HANZ_NAN, HANZ_NAN, 0.0f};
        HanzVec3 sfv = {HANZ_NAN, HANZ_NAN, 0.0f};
        bool headOk = hanzProjectScreen(cam, headWorld, projH, &shv);
        bool feetOk = hanzProjectScreen(cam, feetWorld, projH, &sfv);
        float dx = headWorld.x - camPos.x;
        float dy = headWorld.y - camPos.y;
        float dz = headWorld.z - camPos.z;
        float dist = sqrtf(dx * dx + dy * dy + dz * dz);

        HanzTargetInfo &t = targets[targetCount++];
        t.id = id;
        t.transform = transform;
        t.presenter = presenter;
        t.headWorld = headWorld;
        t.feetWorld = feetWorld;
        t.headX = shv.x;
        t.headY = shv.y;
        t.feetX = sfv.x;
        t.feetY = sfv.y;
        t.dist = dist;
        t.health = health;
        t.isVehicle = false;
        t.alive = alive;
        t.headOk = headOk;
        t.feetOk = feetOk;
        t.onScreen = headOk && feetOk && hanzOnScreen(shv.x, shv.y, checkW, checkH) &&
                     hanzOnScreen(sfv.x, sfv.y, checkW, checkH);
    }

    hanzScanVehicleTargets();

    if (diag) {
        lastDiagNs = nowNs;
        int firstId = targetCount > 0 ? targets[0].id : 0;
        hanzLog("TARGETS count=%d npcSize=%d arr=%d firstId=%d skippedSelf=%d playerId=%d vehicles=%d vehEmptySkipped=%d",
                targetCount, size, arrLen, firstId, skippedSelf, playerId, vehicleCount, vehicleEmptySkipped);
    }

    int lockedIndex = -1;
    if (g_lock_valid && g_locked_target_id != 0) {
        for (int i = 0; i < targetCount; i++) {
            if (targets[i].id == g_locked_target_id && targets[i].alive) {
                lockedIndex = i;
                break;
            }
        }
        if (lockedIndex < 0) {
            g_lock_valid = false;
            g_locked_target_id = 0;
            g_locked_screen_valid = false;
        }
    }
    if (mode == 0) {
        g_lock_valid = false;
        g_locked_target_id = 0;
        g_locked_screen_valid = false;
        lockedIndex = -1;
    }

    if (mode != 0 && !g_lock_valid && g_fire_held && targetCount > 0) {
        float range = (float) AimRangeValue;
        if (range < 1.0f) range = 50.0f;
        float fov = (float) FovValue;
        if (fov < 10.0f) fov = 150.0f;
        float cx = sw * 0.5f;
        float cy = sh * 0.5f;
        int best = -1;
        float bestScore = 1.0e30f;
        for (int i = 0; i < targetCount; i++) {
            HanzTargetInfo &t = targets[i];
            if (!t.alive || t.dist > range) continue;
            float score;
            if (mode == 1) {
                if (sw <= 0 || sh <= 0 || !t.headOk) continue;
                float dx = t.headX - cx;
                float dy = t.headY - cy;
                float s2 = dx * dx + dy * dy;
                if (s2 > fov * fov) continue;
                score = s2;
            } else {
                score = t.dist;
            }
            if (score < bestScore) {
                bestScore = score;
                best = i;
            }
        }
        if (best >= 0) {
            g_lock_valid = true;
            g_locked_target_id = targets[best].id;
            g_locked_aim_world = targets[best].headWorld;
            lockedIndex = best;
            hanzMark(mode == 1 ? "AimLockNormal" : "AimLockFree");
            hanzLog("AIMLOCK id=%d mode=%d dist=%.1f", g_locked_target_id, mode, targets[best].dist);
        }
    }

    if (g_lock_valid && lockedIndex >= 0) {
        g_locked_aim_world = targets[lockedIndex].headWorld;
        if (targets[lockedIndex].headOk) {
            g_locked_screen_x = targets[lockedIndex].headX;
            g_locked_screen_y = targets[lockedIndex].headY;
            g_locked_screen_valid = true;
        } else {
            g_locked_screen_valid = false;
        }
    } else {
        g_locked_screen_valid = false;
    }

    float snap[2048];
    memset(snap, 0, sizeof(snap));
    int count = 0;
    if (anyEsp) {
        static const int boneIds[17] = {0, 7, 8, 9, 10, 13, 15, 17, 14, 16, 18, 1, 3, 5, 2, 4, 6};
        for (int i = 0; i < targetCount && count < 48; i++) {
            HanzTargetInfo &t = targets[i];
            if (!t.headOk) continue;
            if (!t.onScreen) continue;
            float hx = t.headX;
            float hy = t.headY;
            float fx = t.feetOk ? t.feetX : hx;
            float fy = t.feetOk ? t.feetY : hy + 40.0f;
            float *e = &snap[12 + count * 42];
            e[0] = hx;
            e[1] = hy;
            e[2] = fx;
            e[3] = fy;
            e[4] = t.health;
            e[5] = t.dist;
            e[6] = (float) (1 | (t.id == g_locked_target_id && g_lock_valid ? 2 : 0) |
                             (t.isVehicle ? 4 : 0));
            e[7] = (float) t.id;
            if (!t.isVehicle && EspSkeletonToggle.value && hanzUnityObjAlive(t.presenter)) {
                for (int j = 0; j < 17; j++) {
                    float bx = HANZ_NAN;
                    float by = HANZ_NAN;
                    void *bt = hanzGetBone(t.presenter, boneIds[j]);
                    if (hanzUnityObjAlive(bt)) {
                        HanzVec3 bp = hanzTransformPos(bt);
                        HanzVec3 sp = {0.0f, 0.0f, 0.0f};
                        if (hanzFinite(bp.x) && hanzFinite(bp.y) && hanzFinite(bp.z) &&
                            hanzProjectScreen(cam, bp, projH, &sp)) {
                            bx = sp.x;
                            by = sp.y;
                        }
                    }
                    e[8 + j * 2] = bx;
                    e[9 + j * 2] = by;
                }
            } else {
                for (int j = 0; j < 17; j++) {
                    e[8 + j * 2] = HANZ_NAN;
                    e[9 + j * 2] = HANZ_NAN;
                }
            }
            count++;
        }
    }

    snap[0] = (float) count;
    snap[1] = (float) FovValue;
    snap[2] = (float) mode;
    snap[3] = (g_lock_valid && g_locked_screen_valid) ? g_locked_screen_x : HANZ_NAN;
    snap[4] = (g_lock_valid && g_locked_screen_valid) ? g_locked_screen_y : HANZ_NAN;
    snap[5] = g_lock_valid ? 1.0f : 0.0f;
    snap[6] = (float) sw;
    snap[7] = (float) sh;
    snap[8] = (float) flags;
    snap[9] = (float) g_locked_target_id;
    snap[10] = (float) EspLineStartValue;
    hanzWriteSnapshot(snap);
}

void (*old_TrafficAddVehicle)(void *instance, void *status);
void TrafficAddVehicle(void *instance, void *status) {
    old_TrafficAddVehicle(instance, status);
    if (hanzPtrOk(instance)) g_traffic_manager = instance;
}

void (*old_SmartCarAddVehicle)(void *instance, void *status);
void SmartCarAddVehicle(void *instance, void *status) {
    old_SmartCarAddVehicle(instance, status);
    if (hanzPtrOk(instance)) g_smart_car_manager = instance;
}

void (*old_SmartHeliAddVehicle)(void *instance, void *status);
void SmartHeliAddVehicle(void *instance, void *status) {
    old_SmartHeliAddVehicle(instance, status);
    if (hanzPtrOk(instance)) g_smart_heli_manager = instance;
}

void (*old_SpecialAddVehicle)(void *instance, void *status);
void SpecialAddVehicle(void *instance, void *status) {
    old_SpecialAddVehicle(instance, status);
    if (hanzPtrOk(instance)) g_special_vehicle_manager = instance;
}

void (*old_AdsShowInterstitial)(void *instance, void *placement);
void AdsShowInterstitial(void *instance, void *placement) {
    hanzMark("NoAdsInterstitial");
}

bool (*old_AdsIsInterstitialReady)(void *instance);
bool AdsIsInterstitialReady(void *instance) {
    return false;
}

void (*old_AdMobToggleBanner)(void *instance, bool show, void *ltv);
void AdMobToggleBanner(void *instance, bool show, void *ltv) {
    hanzMark("NoAdsBanner");
}

void (*old_AdMobBannerToggle)(void *instance, bool show, void *ltv);
void AdMobBannerToggle(void *instance, bool show, void *ltv) {
    hanzMark("NoAdsBanner");
}

void (*old_NaxeexAdsToggleBanner)(void *instance, bool show);
void NaxeexAdsToggleBanner(void *instance, bool show) {
    hanzMark("NoAdsBanner");
}

void (*old_NaxeexAdsShowInterstitial)(void *instance);
void NaxeexAdsShowInterstitial(void *instance) {
    hanzMark("NoAdsInterstitial");
}

void (*old_GameWheelPostResolved)(void *instance);
void GameWheelPostResolved(void *instance) {
    old_GameWheelPostResolved(instance);
    if (hanzPtrOk(instance)) {
        *reinterpret_cast<uint8_t *>(reinterpret_cast<uint8_t *>(instance) + 0xAC) = 1;
    }
}

void (*old_GameWheelSetBlockStatus)(void *instance, bool blocked);
void GameWheelSetBlockStatus(void *instance, bool blocked) {
    old_GameWheelSetBlockStatus(instance, true);
    if (hanzPtrOk(instance)) {
        *reinterpret_cast<uint8_t *>(reinterpret_cast<uint8_t *>(instance) + 0xAC) = 1;
    }
}

void (*old_GameWheelOpenPanel)(void *instance);
void GameWheelOpenPanel(void *instance) {
    hanzMark("NoLuckySpin");
}

void (*old_NpcLateUpdate)(void *instance);
void NpcLateUpdate(void *instance) {
    if (hanzPtrOk(instance)) g_npc_manager = instance;
    old_NpcLateUpdate(instance);
    hanzUpdateGameState();
}

void (*old_CameraMove)(void *instance, float deltaTime);
void CameraMove(void *instance, float deltaTime) {
    if (hanzPtrOk(instance)) g_camera_manager = instance;
    old_CameraMove(instance, deltaTime);
    hanzUpdateGameState();
}

jint GetEspSnapshot(JNIEnv *env, jobject thiz, jfloatArray out) {
    if (out == NULL) return 0;
    float local[2048];
    for (int i = 0; i < 4; i++) {
        uint32_t s1 = __atomic_load_n(&g_esp_seq, __ATOMIC_ACQUIRE);
        memcpy(local, g_esp_snapshot, sizeof(local));
        uint32_t s2 = __atomic_load_n(&g_esp_seq, __ATOMIC_ACQUIRE);
        if (s1 == s2 && (s1 & 1u) == 0u) break;
    }
    jsize len = env->GetArrayLength(out);
    int n = (int) (sizeof(local) / sizeof(local[0]));
    if (n > len) n = (int) len;
    env->SetFloatArrayRegion(out, 0, n, local);
    return (jint) local[0];
}

void SetEspScreen(JNIEnv *env, jobject thiz, jint width, jint height) {
    if (width > 0 && height > 0) {
        g_esp_screen_w = (int) width;
        g_esp_screen_h = (int) height;
    }
}

static void hanzLogHookSymbols() {
    struct HanzHookSymbol {
        const char *name;
        void *addr;
    };
    HanzHookSymbol syms[] = {
        {"Fire", (void *) Fire},
        {"Precision", (void *) Precision},
        {"LoadedAmmo", (void *) LoadedAmmo},
        {"WeaponAvailableToShoot", (void *) WeaponAvailableToShoot},
        {"StartReloading", (void *) StartReloading},
        {"DecreaseAmmo", (void *) DecreaseAmmo},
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
        {"InputChangedBase", (void *) InputChangedBase},
        {"InputChangedKinetic", (void *) InputChangedKinetic},
        {"InputChangedGrenade", (void *) InputChangedGrenade},
        {"GetCameraUseDirection", (void *) GetCameraUseDirection},
        {"ProjectileFixed", (void *) ProjectileFixed},
        {"HomingProjectileFixed", (void *) HomingProjectileFixed},
        {"TrafficAddVehicle", (void *) TrafficAddVehicle},
        {"SmartCarAddVehicle", (void *) SmartCarAddVehicle},
        {"SmartHeliAddVehicle", (void *) SmartHeliAddVehicle},
        {"SpecialAddVehicle", (void *) SpecialAddVehicle},
        {"AdsShowInterstitial", (void *) AdsShowInterstitial},
        {"AdsIsInterstitialReady", (void *) AdsIsInterstitialReady},
        {"AdMobToggleBanner", (void *) AdMobToggleBanner},
        {"AdMobBannerToggle", (void *) AdMobBannerToggle},
        {"NaxeexAdsToggleBanner", (void *) NaxeexAdsToggleBanner},
        {"NaxeexAdsShowInterstitial", (void *) NaxeexAdsShowInterstitial},
        {"GameWheelPostResolved", (void *) GameWheelPostResolved},
        {"GameWheelSetBlockStatus", (void *) GameWheelSetBlockStatus},
        {"GameWheelOpenPanel", (void *) GameWheelOpenPanel},
        {"ExplosiveBulletType", (void *) ExplosiveBulletType},
        {"NpcLateUpdate", (void *) NpcLateUpdate},
        {"CameraMove", (void *) CameraMove},
        {"GetEspSnapshot", (void *) GetEspSnapshot},
        {"SetEspScreen", (void *) SetEspScreen},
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
    g_hanz_il2cpp = (uintptr_t) getAbsoluteAddress(targetLibName, 0);
    if (g_hanz_il2cpp == 0) g_hanz_il2cpp = g_hanz_target_base;
    hanzLog("IL2CPP_BASE %p", (void *) g_hanz_il2cpp);

#if defined(__aarch64__)
    HOOK_LIB("libil2cpp.so", "0x25AD3B4", Fire, old_Fire);
    HOOK_LIB("libil2cpp.so", "0x25AD3C4", Precision, old_Precision);
    HOOK_LIB("libil2cpp.so", "0x25BC174", LoadedAmmo, old_LoadedAmmo);
    HOOK_LIB("libil2cpp.so", "0x25BC2E0", WeaponAvailableToShoot, old_WeaponAvailableToShoot);
    HOOK_LIB("libil2cpp.so", "0x25BC558", StartReloading, old_StartReloading);
    HOOK_LIB("libil2cpp.so", "0x25B4258", DecreaseAmmo, old_DecreaseAmmo);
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
    HOOK_LIB("libil2cpp.so", "0x25BBB28", InputChangedBase, old_InputChangedBase);
    HOOK_LIB("libil2cpp.so", "0x25B3214", InputChangedKinetic, old_InputChangedKinetic);
    HOOK_LIB("libil2cpp.so", "0x25AFF0C", InputChangedGrenade, old_InputChangedGrenade);
    HOOK_LIB("libil2cpp.so", "0x25B1F88", GetCameraUseDirection, old_GetCameraUseDirection);
    HOOK_LIB("libil2cpp.so", "0x23E1738", ProjectileFixed, old_ProjectileFixed);
    HOOK_LIB("libil2cpp.so", "0x23DF974", HomingProjectileFixed, old_HomingProjectileFixed);
    HOOK_LIB("libil2cpp.so", "0x2507F84", TrafficAddVehicle, old_TrafficAddVehicle);
    HOOK_LIB("libil2cpp.so", "0x25322A8", SmartCarAddVehicle, old_SmartCarAddVehicle);
    HOOK_LIB("libil2cpp.so", "0x2528E78", SmartHeliAddVehicle, old_SmartHeliAddVehicle);
    HOOK_LIB("libil2cpp.so", "0x251A24C", SpecialAddVehicle, old_SpecialAddVehicle);
    HOOK_LIB("libil2cpp.so", "0x23CDBA4", AdsShowInterstitial, old_AdsShowInterstitial);
    HOOK_LIB("libil2cpp.so", "0x23CE618", AdsIsInterstitialReady, old_AdsIsInterstitialReady);
    HOOK_LIB("libil2cpp.so", "0x23C8BE8", AdMobToggleBanner, old_AdMobToggleBanner);
    HOOK_LIB("libil2cpp.so", "0x23C8C0C", AdMobBannerToggle, old_AdMobBannerToggle);
    HOOK_LIB("libil2cpp.so", "0x23CBBDC", NaxeexAdsToggleBanner, old_NaxeexAdsToggleBanner);
    HOOK_LIB("libil2cpp.so", "0x23CBEE4", NaxeexAdsShowInterstitial, old_NaxeexAdsShowInterstitial);
    HOOK_LIB("libil2cpp.so", "0x239568C", GameWheelPostResolved, old_GameWheelPostResolved);
    HOOK_LIB("libil2cpp.so", "0x2395EB0", GameWheelSetBlockStatus, old_GameWheelSetBlockStatus);
    HOOK_LIB("libil2cpp.so", "0x2396A44", GameWheelOpenPanel, old_GameWheelOpenPanel);
    HOOK_LIB("libil2cpp.so", "0x25AD444", ExplosiveBulletType, old_ExplosiveBulletType);
    HOOK_LIB("libil2cpp.so", "0x264F6E4", NpcLateUpdate, old_NpcLateUpdate);
    HOOK_LIB("libil2cpp.so", "0x26FD264", CameraMove, old_CameraMove);
    LOGI(OBFUSCATE("HanzMod hooks installed"));
    hanzLog("HOOKS_DONE");
#endif

    return NULL;
}

jobjectArray GetFeatureList(JNIEnv *env, jobject context) {
    jobjectArray ret;

    const char *features[] = {
        OBFUSCATE("VerticalTab__Weapons,Player,World,Aimbot,"),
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
        OBFUSCATE("TabAdd__2__28_Toggle_Free Shop (Unlock All)"),

        OBFUSCATE("TabAdd__3__Category_ESP / Aimbot"),
        OBFUSCATE("TabAdd__3__29_Toggle_ESP Line"),
        OBFUSCATE("TabAdd__3__30_Toggle_ESP Box"),
        OBFUSCATE("TabAdd__3__31_Toggle_ESP Health"),
        OBFUSCATE("TabAdd__3__32_Toggle_ESP Skeleton"),
        OBFUSCATE("TabAdd__3__33_Toggle_Aimbot Normal"),
        OBFUSCATE("TabAdd__3__34_Toggle_Aimbot Free"),
        OBFUSCATE("TabAdd__3__37_SeekBar_FOV Radius_150_800"),
        OBFUSCATE("TabAdd__3__38_SeekBar_Aim Range_50_300"),
        OBFUSCATE("TabAdd__3__39_SeekBar_ESP Line Start (0=Bawah 100=Atas)_0_100"),
        OBFUSCATE("TabAdd__3__40_InputValue_1000_Bullet Speed"),
        OBFUSCATE("TabAdd__3__41_Toggle_Target Vehicles"),
        OBFUSCATE("TabAdd__3__35_Toggle_Bullet Homing"),
        OBFUSCATE("TabAdd__3__36_Toggle_Bullet Explosion")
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
        case 29: EspLineToggle = boolean; break;
        case 30: EspBoxToggle = boolean; break;
        case 31: EspHealthToggle = boolean; break;
        case 32: EspSkeletonToggle = boolean; break;
        case 33: AimbotNormalToggle = boolean; if (boolean) AimbotFreeToggle = false; break;
        case 34: AimbotFreeToggle = boolean; if (boolean) AimbotNormalToggle = false; break;
        case 35: HomingToggle = boolean; break;
        case 36: BulletExplosionToggle = boolean; break;
        case 37: if (value >= 1) FovValue = value; break;
        case 38: if (value >= 1) AimRangeValue = value; break;
        case 39:
            if (value < 0) value = 0;
            if (value > 100) value = 100;
            EspLineStartValue = value;
            break;
        case 40:
            if (value < 1) value = 1;
            if (value > 1000) value = 1000;
            BulletSpeedValue = value;
            break;
        case 41: TargetVehiclesToggle = boolean; break;
    }
    hanzLog("STATE fire=%d prec=%d ammo=%d dmg=%d reload=%d expl=%d sp=%d level=%d exp=%d score=%d "
            "heli=%d ghost=%d armor=%d stamina=%d gems=%d money=%d rmPolice=%d rewardExp=%d god=%d "
            "speed=%d jump=%d noShoot=%d rico=%d underwater=%d friendsGod=%d driveUnderwater=%d "
            "stars=%d feet=%d shopFree=%d espL=%d espB=%d espH=%d espS=%d aimN=%d aimF=%d homing=%d bulletExpl=%d fov=%d range=%d "
            "lineStart=%d bulletSpeed=%d targetVeh=%d",
            (int) FireToggle.value, (int) PrecisionToggle.value, (int) AmmoToggle.value,
            (int) DamageToggle.value, (int) ReloadToggle.value, (int) ExplosiveToggle.value,
            (int) SpToggle.value, (int) LevelToggle.value, (int) ExpToggle.value,
            (int) ScoreToggle.value, (int) HeliToggle.value, (int) GhostToggle.value,
            (int) ArmorToggle.value, (int) StaminaToggle.value, (int) GemsToggle.value,
            (int) MoneyToggle.value, (int) RemovePoliceToggle.value, (int) RewardExpToggle.value,
            (int) GodToggle.value, SpeedValue, JumpValue, (int) NoShootToggle.value,
            (int) RicoToggle.value, (int) UnderwaterToggle.value, (int) FriendsGodToggle.value,
            (int) DriveUnderwaterToggle.value, (int) PoliceStarsToggle.value, (int) FeetToggle.value,
            (int) ShopFreeToggle.value, (int) EspLineToggle.value, (int) EspBoxToggle.value,
            (int) EspHealthToggle.value, (int) EspSkeletonToggle.value, (int) AimbotNormalToggle.value,
            (int) AimbotFreeToggle.value, (int) HomingToggle.value, (int) BulletExplosionToggle.value,
            FovValue, AimRangeValue, EspLineStartValue, BulletSpeedValue, (int) TargetVehiclesToggle.value);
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
        {OBFUSCATE("GetEspSnapshot"), OBFUSCATE("([F)I"), reinterpret_cast<void *>(GetEspSnapshot)},
        {OBFUSCATE("SetEspScreen"), OBFUSCATE("(II)V"), reinterpret_cast<void *>(SetEspScreen)},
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
