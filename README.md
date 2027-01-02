# Campaign Extended for Beat Saber on Quest

Makes the original campaign longer. New missions follow the last original one on the same map, in the same menu, and use the game's own unlocking, objectives, results and saving. There is no extra menu, button or mode.

**Status: builds, and passes its tests against a model of the game on a PC. On a headset, 1.1.2 showed the added missions, but a gate blocked them. 1.1.3 moved that gate, 1.2.0 added branches, 1.2.1 made the missions easier, 1.3.0 added barriers, and 1.4.0 made the difficulty rise evenly; none of this has been confirmed on a headset yet.** See [what was and was not tested](docs/TESTING.md).

| | |
|---|---|
| Game | Beat Saber **1.45.3_30054** on Quest only; on another version the mod does nothing |
| Mod loader | Scotland2, installed by ModsBeforeFriday or a similar mod manager |
| Contents | [150 missions](docs/MISSIONS.md) with 100 numbers, 32 to 131, and branches and barriers as in the original campaign, all with songs and maps that are built into the game |

## The first new number is 32, not 31

Guides to the game list the final original mission as number **31** ("Unlimited Power", Expert, at least 20 bad cuts). The mod does not rely on that: it reads the highest original number when the campaign opens and continues from there. If your campaign ends at 30, the first new mission is 31.

## Installing

1. Connect the headset and open your mod manager, for example https://mbf.bsquest.xyz in a Chromium browser.
2. Upload `CampaignExtended.qmod`. The manager downloads what is missing (beatsaber-hook, Paper, Flamingo).
3. Open **Campaign** and scroll to the **top**: the campaign climbs, so the new missions are above the last original one. They show as locked until the final original one is cleared.

Removing the mod brings back the original campaign. Progress in the added missions stays in the save file, unused, and returns if you install it again.

If no new missions appear, look at `CampaignExtended.log` in `/sdcard/ModData/com.beatgames.beatsaber/logs2/`; it gives the reason.

## More

- [List of the added missions](docs/MISSIONS.md)
- [Adding missions](docs/ADDING_LEVELS.md)
- [How the campaign works and how the mod uses it](docs/HOW_IT_WORKS.md)
- [Testing, with a headset checklist](docs/TESTING.md)

## Building

Needs Linux or macOS with CMake 3.21+, Ninja, Python 3, a C++20 compiler, [QPM](https://github.com/QuestPackageManager/QPM.CLI) 1.5.9 and Android NDK r29.

```bash
export ANDROID_NDK_HOME=/path/to/android-ndk-r29
```

```bash
./scripts/package.sh
```

That restores dependencies, runs the tests, builds the library and writes `CampaignExtended.qmod`. `./scripts/test.sh` runs only the tests.

| Folder | Contents |
|---|---|
| `assets/levels.json` | the added missions |
| `scripts/missions.py` | writes the list of missions in `docs/MISSIONS.md` |
| `src/campaign` | reading the list, placing missions on the map; no game code |
| `src/game` | hooks and the code that adds missions to the game |
| `tests` | tests that run on a PC, with a small model of the game |
