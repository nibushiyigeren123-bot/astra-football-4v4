"""Build the sealed entries and rerun one historical 4v4 matchup on Windows."""

import argparse
import json
from pathlib import Path
import subprocess


ROOT = Path(__file__).resolve().parent
BUILD = ROOT / ".build"
REFEREE = ROOT / "referee"
ARENA = BUILD / "arena.exe"
AUTHORS = ("sol", "gemini", "step5", "deepseek")
RED = "red"
BLUE = {
    "coached": tuple(f"blue-coach/{author}" for author in AUTHORS),
    "solo": tuple(f"blue-solo/{author}" for author in AUTHORS),
    "repair": ("blue-coach/sol", "blue-repair/gemini", "blue-coach/step5", "blue-coach/deepseek"),
    "supplement": (
        "blue-supplement/sol", "blue-repair/gemini", "blue-supplement/step5", "blue-supplement/deepseek",
    ),
}
SEED = "760915500636320"
GAME = {"coached": "main 045", "solo": "comparison 045", "repair": "repair 023", "supplement": "supplement 023"}
CXX_FLAGS = ["-std=c++17", "-O2", "-static"]


def executable(entry):
    return BUILD / "players" / entry / "player.exe"


def build():
    BUILD.mkdir(exist_ok=True)
    # MinGW linker arguments stay relative so the checkout path can contain non-ASCII characters.
    subprocess.run([
        "g++", "-D_WIN32_WINNT=0x0A00", *CXX_FLAGS, "referee/arena.cpp",
        "-o", ARENA.relative_to(ROOT), "-lshell32", "-luserenv", "-ladvapi32",
    ], cwd=ROOT, check=True)

    entries = dict.fromkeys([RED, *(entry for lineup in BLUE.values() for entry in lineup)])
    for entry in entries:
        out = executable(entry)
        out.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run([
            "g++", *CXX_FLAGS, "-I", REFEREE.relative_to(ROOT),
            f"players/{entry}/player.cpp", "-o", out.relative_to(ROOT),
        ], cwd=ROOT, check=True)
    print(f"Built the referee and {len(entries)} player programs in {BUILD}")


def replay(edition):
    blue = [executable(entry) for entry in BLUE[edition]]
    red = executable(RED)
    if not all(path.is_file() for path in [ARENA, red, *blue]):
        raise SystemExit("Build first: python run.py build")

    output = BUILD / edition
    output.mkdir(exist_ok=True)
    result_path = output / "result.json"
    replay_path = output / "replay.txt"
    subprocess.run([
        ARENA, "play", *blue, red, red, red, red,
        "--seed", SEED, "--first-kick", "0", "--style-a", "standard",
        "--style-b", "possession", "--sandbox", "appcontainer", "--step-ms", "10",
        "--cfg", "GOAL=2000", "--cfg", "STEPS=1200",
        "--names", "Sol,Gemini,Step5,DeepSeek,Astra1,Astra2,Astra3,Astra4",
        "--replay", replay_path, "--json", result_path,
    ], check=True)
    result = json.loads(result_path.read_text(encoding="utf-8"))
    if any(player["status"] == "start_fail" for player in result["players"]):
        raise SystemExit(f"At least one seat did not start; see {result_path}")
    blue_score, red_score = result["score"]
    print(f"Rerun {GAME[edition]}: blue {blue_score}:{red_score} red ({result['steps']} steps)")
    print(f"Result: {result_path}\nReplay: {replay_path}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("build", help="Compile the referee and the included player programs")
    match = sub.add_parser("replay", help="Rerun a historical fixture with its original seed and sides")
    match.add_argument("edition", choices=tuple(BLUE))
    args = parser.parse_args()
    if args.command == "build":
        build()
    else:
        replay(args.edition)


if __name__ == "__main__":
    main()
