#!/usr/bin/env python3
"""Create a new OpenFX plugin from Templates/NewPlugin.

    python3 DaVinciPlugins/Templates/new-plugin.py MyEffect

Copies Templates/NewPlugin to Plugins/MyEffect and replaces every "NewPlugin"
in its files (and file names) with MyEffect. Nothing else is changed: you still
add MyEffect to BARRY_ENABLED_PLUGINS in DaVinciPlugins/CMakeLists.txt yourself.
Works with any Python 3, on Windows too.
"""
import argparse
import re
import shutil
import sys
from pathlib import Path

TOKEN = "NewPlugin"
NAME_RE = re.compile(r"^[A-Za-z][A-Za-z0-9]*$")


def rewrite(path: Path, name: str) -> None:
    """Replace the token in a text file. Binary files are left as they are."""
    try:
        text = path.read_text(encoding="utf-8")
    except UnicodeDecodeError:
        return
    if TOKEN in text:
        path.write_text(text.replace(TOKEN, name), encoding="utf-8")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("name", help="plugin name: letters and digits, starting with a letter, e.g. MyEffect")
    args = parser.parse_args()
    name = args.name

    if not NAME_RE.match(name):
        print(f"error: '{name}' is not a valid name. Use letters and digits only, starting with a letter.", file=sys.stderr)
        return 2
    if name == TOKEN:
        print(f"error: choose a name other than the template's '{TOKEN}'.", file=sys.stderr)
        return 2

    # This file lives in DaVinciPlugins/Templates/.
    root = Path(__file__).resolve().parent.parent
    template = root / "Templates" / TOKEN
    dest = root / "Plugins" / name
    if not template.is_dir():
        print(f"error: template not found: {template}", file=sys.stderr)
        return 1
    if dest.exists():
        print(f"error: {dest} already exists. Pick another name.", file=sys.stderr)
        return 1

    shutil.copytree(template, dest)

    # Rename any path that carries the token, deepest first, then rewrite files.
    for path in sorted(dest.rglob(f"*{TOKEN}*"), key=lambda p: len(p.parts), reverse=True):
        path.rename(path.with_name(path.name.replace(TOKEN, name)))
    for path in dest.rglob("*"):
        if path.is_file():
            rewrite(path, name)

    # The template README explains the template itself; a new plugin gets a short one.
    (dest / "README.md").write_text(
        f"# {name}\n\n"
        "An OpenFX effect for DaVinci Resolve, created from the DaVinciPlugins template\n"
        "(see ../../Templates/README.md for how the files fit together).\n",
        encoding="utf-8")

    print(f"Created {dest.relative_to(root)}")
    print()
    print("Next steps:")
    print(f"  1. Add '{name}' to BARRY_ENABLED_PLUGINS in DaVinciPlugins/CMakeLists.txt")
    print("     (the default list is the semicolon-separated string near the top of that file).")
    print("  2. Change the label, grouping and parameters in src/Plugin.cpp and src/Inspector.cpp.")
    print(f"  3. Build and test: cmake -S DaVinciPlugins -B build -DOFX_SDK_DIR=<openfx> -DBARRY_ENABLED_PLUGINS={name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
