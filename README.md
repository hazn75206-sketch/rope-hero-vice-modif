# HanzMod

Floating mod menu for **Rope Hero Vice Town 7.3.8** (Android arm64-v8a).

## Features

- Weapons: Rapid Fire, Weapon Precision, Unlimited Ammo, One Hit Kill, Fast Reload, Explosive Ammo, Shoot Underwater, Shoot From Feet
- Player: Infinite Skill Points, Max Level, Mission EXP, Record Score, Armor, Frozen Stamina, Gems, Money, God Mode, Walk Speed, Jump Height, All Unlimited
- World: No Helicopter, Ghost City, Remove Police, Reward EXP, Pedestrians Do Not Shoot, Friends God Mode, Drive Underwater, Police Stars

## Build

GitHub Actions builds the debug APK on every push to `main`.

Artifact name: `HanzMod-debug-apk`

APK path: `app/build/outputs/apk/debug/app-debug.apk`

## Files For Injection

- `classes.dex`
- `lib/arm64-v8a/libHanzMod.so`

Target game library: `libil2cpp.so`

## License

GPL-3.0. See `LICENSE`.
