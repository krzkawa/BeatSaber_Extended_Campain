#!/usr/bin/env python3
"""Writes docs/MISSIONS.md from assets/levels.json.

With --fetch, first downloads the note counts, highest scores and difficulty ratings of every song in the list from BeatLeader
into tests/song_facts.json, which the tests compare the missions with.
"""
import concurrent.futures
import json
import pathlib
import sys
import urllib.request

root = pathlib.Path(__file__).resolve().parent.parent
levels = json.loads((root / "assets/levels.json").read_text())["levels"]
facts_file = root / "tests/song_facts.json"


def map_of(level):
    return f'{level.get("characteristic", "Standard")}/{level["difficulty"]}'


known = json.loads(facts_file.read_text())


def fetch(song):
    request = urllib.request.Request(f"https://api.beatleader.com/leaderboards/hash/{song}", headers={"User-Agent": "campaign-tool"})
    with urllib.request.urlopen(request, timeout=30) as response:
        data = json.load(response)
    if data["song"]["hash"] != song:
        sys.exit(f'{song} is spelled {data["song"]["hash"]}')
    wanted = {map_of(level) for level in levels if level["song"] == song}
    maps = {}
    boards = [board["difficulty"] for board in data["leaderboards"]]
    for d in boards:
        name = f'{d["modeName"]}/{d["difficultyName"]}'
        if name in wanted:
            maps[name] = {"notes": d["notes"], "score": d["maxScore"], "nps": round(d["nps"], 1)}
            # how hard it is to survive, at normal and at faster speed; maps without arrows are not rated, so take the same map with arrows
            rated = d if d["passRating"] else next(b for b in boards if (b["modeName"], b["difficultyName"]) == ("Standard", d["difficultyName"]))
            ratings = {"strain": rated["passRating"], "fasterStrain": (rated["modifiersRating"] or {}).get("fsPassRating", 0)}
            # ratings change, and are 0 for a while when they do, so one that is known stays
            before = known.get(song, {}).get("maps", {}).get(name, {})
            maps[name] |= {key: before.get(key) or round(value or 0, 2) for key, value in ratings.items()}
    if missing := wanted - maps.keys():
        sys.exit(f"{song} has no {missing}")
    return song, {"name": data["song"]["name"].split(" [")[0], "maps": dict(sorted(maps.items()))}


if "--fetch" in sys.argv:
    songs = sorted({level["song"] for level in levels if not level["song"].startswith("custom_level_")})
    with concurrent.futures.ThreadPoolExecutor(6) as pool:
        facts_file.write_text(json.dumps(dict(pool.map(fetch, songs)), indent=1, ensure_ascii=False) + "\n")
facts = json.loads(facts_file.read_text())

names = {"score": "Score", "combo": "Combo", "fullCombo": "Full combo", "misses": "Misses", "badCuts": "Bad cuts"}
words = {"min": "at least", "max": "at most", "equal": "exactly"}


def goal(objective):
    text = names.get(objective["type"], objective["type"])
    return text + "".join(f" {word} {objective[key]:,}" for key, word in words.items() if key in objective)


rows = []
barriers = []
number = 31  # the last original mission
for i, level in enumerate(levels):
    branch = level.get("branch", False)
    number += not branch
    if level.get("barrier"):
        # as in src/campaign/layout.cpp, for the 51 original missions
        numbers = number - 32
        barriers.append(f"- before {number}: {51 * 9 // 10 + numbers + (i - numbers) // 2} missions")
    lane = 0 if not branch else lane + 1
    split = branch or (i + 1 < len(levels) and levels[i + 1].get("branch", False))
    label = f"{number}{chr(97 + lane)}" if split else str(number)
    if level.get("deadEnd"):
        label += " (optional)"
    song = facts.get(level["song"], {"name": level["song"], "maps": {}})
    speed = song["maps"].get(map_of(level), {}).get("nps", "")
    kind = level["difficulty"].replace("ExpertPlus", "Expert+")
    if "characteristic" in level:
        kind += f' ({level["characteristic"]})'
    goals = ", ".join(map(goal, level["objectives"])) or "Finish"
    modifiers = level.get("modifiers", [])
    fact = song["maps"].get(map_of(level), {})
    faster = "fasterSong" in modifiers
    rating = fact["fasterStrain" if faster else "strain"] + 0.5 * (len(modifiers) - faster) if fact else 0
    rows.append(f'| {label} | {song["name"]} | {kind} | {rating:.1f} | {speed} | {goals} | {", ".join(level.get("modifiers", []))} |')
(root / "docs/MISSIONS.md").write_text(
    "# The added missions\n\n"
    "Written by `scripts/missions.py`; do not edit. The last original mission is 31. Missions with the same number are different ways to go on: "
    "clearing any of them is enough, except that optional ones lead nowhere. "
    "Notes per second are without speed modifiers. The rating says how hard it is to survive, modifiers included; it rises in a straight line.\n\n"
    "| | Song | Map | Rating | Notes/s | Goals | Modifiers |\n|---|---|---|---|---|---|---|\n" + "\n".join(rows) + "\n\n"
    "## Barriers\n\nEach opens after this many cleared missions, original ones included, whichever they are:\n\n" + "\n".join(barriers) + "\n"
)
