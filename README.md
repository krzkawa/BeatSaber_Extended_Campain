# Campaign Extended for Beat Saber (Quest)

Adds more missions to the original Beat Saber campaign. The new missions continue after the vanilla campaign and use the same map, menu and progression system.

No extra menus, buttons or separate game modes. Just more campaign.

**Status:** The mod builds and passes its PC tests, but still needs more testing on an actual Quest headset. Version 1.1.2 showed the new missions, but they couldn't be accessed because of a progression issue. Several updates have been made since then, including new branches, difficulty adjustments and barriers, but these changes haven't been tested on a headset yet.

## Details

- **Game:** Beat Saber 1.45.3 on Quest.
- **Mod loader:** Scotland2.
- **Content:** 150 additional missions, numbered 32–131, using songs and maps already in the game.

The first added mission isn't necessarily always number 32. The mod checks where your original campaign ends and continues from there.

## Installation

1. Connect your Quest and open [ModsBeforeFriday](https://mbf.bsquest.xyz).
2. Upload `CampaignExtended.qmod`.
3. Open Beat Saber, go to Campaign and scroll to the top.

The new missions will be locked until you finish the original campaign.

Removing the mod restores the original campaign. Your progress in the added missions is kept in your save file, so it'll be there if you reinstall the mod.

If something isn't working, check `CampaignExtended.log` in:

`/sdcard/ModData/com.beatgames.beatsaber/logs2/`


## Building

Requires Linux or macOS, CMake, Ninja, Python 3, a C++20 compiler, QPM 1.5.9 and Android NDK r29.

```bash
export ANDROID_NDK_HOME=/path/to/android-ndk-r29
./scripts/package.sh
```

To run the tests separately:

```bash
./scripts/test.sh
```
