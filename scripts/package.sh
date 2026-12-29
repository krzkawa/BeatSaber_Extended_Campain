#!/usr/bin/env bash
# Restores dependencies, runs the tests, builds the library and writes CampaignExtended.qmod.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${ANDROID_NDK_HOME:?Set ANDROID_NDK_HOME to an NDK r29 folder}"
qpm restore
./scripts/test.sh
cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo .
ninja -C build
qpm qmod manifest
rm -f CampaignExtended.qmod
python3 - <<'PY'
import json, zipfile
manifest = json.load(open("mod.json"))
assert manifest["lateModFiles"] == ["libcampaignextended.so"], manifest["lateModFiles"]
assert manifest["packageVersion"] and manifest["dependencies"] and manifest["fileCopies"]
with zipfile.ZipFile("CampaignExtended.qmod", "w", zipfile.ZIP_DEFLATED) as z:
    z.write("mod.json")
    for name in manifest["lateModFiles"]:
        z.write(f"build/{name}", name)
    for copy in manifest["fileCopies"]:
        z.write(f"assets/{copy['name']}", copy["name"])
print("CampaignExtended.qmod:", ", ".join(i.filename for i in zipfile.ZipFile("CampaignExtended.qmod").infolist()))
PY
