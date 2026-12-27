#!/usr/bin/env python3
"""
Take every raw capture, into <work folder>/raw, by running Fernanda on a
virtual display and driving it with xdotool. MakeVaults.py comes first and
Compose.py after.

Usage: Capture.py <work folder> <Fernanda's program> <Qt folder>

The work folder needs a fonts/ folder with Selawik's .ttf files in it. It's also
Fernanda's home folder, and Settings shows its path, so give it a name that
looks right in a picture.

Clicks are at fixed places in the window, in the constants below, so a change
to Fernanda's layout can move what they're meant for. Look at the captures
before composing them.
"""

import json
import os
import subprocess
import sys
import time
from pathlib import Path

from PIL import Image, ImageChops, ImageStat

DISPLAY = ":98"
SCREEN = "3800x2400x24"
SCALE = 2

# Sizes and places are in real pixels, so twice what Fernanda counts
VAULT_SIZE = (2480, 1640)
SPLIT_SIZE = (3000, 1800)
GALLERY_SIZE = (1960, 1700)
SETTINGS_SIZE = (2160, 1580)

GIT_PAGE_BUTTON = (96, 36)
GIT_FIRST_FILE = (130, 229)
GIT_SUMMARY = (260, 1303)
GIT_DESCRIPTION = (260, 1395)
SETTINGS_BUTTON = (484, 1562)
SETTINGS_APPEARANCE = (130, 320)
OUT_OF_THE_WAY = (3750, 2350)

# Windows' default accent, since the system's isn't there to follow
ACCENT = "#0078d4"

# The bands' themes, from red to violet, made for the picture. They don't come
# with Fernanda. For each: the window's background, the editor's, its line
# highlight, and the text and accent both share
RAINBOW = {
    "red": ("#b3202e", "#cb2f3c", "#d8505a", "#fff4ea", "#ffd9a0"),
    "orange": ("#e06a1f", "#f2812f", "#f79a54", "#2e1204", "#6b1a06"),
    "yellow": ("#eeb422", "#f9ca45", "#fcd970", "#2f2203", "#7a3e00"),
    "green": ("#46a355", "#5dbb69", "#7dca86", "#07240f", "#0b4a24"),
    "teal": ("#15989c", "#2bb1b3", "#55c2c3", "#04262a", "#064a52"),
    "blue": ("#1d5fb4", "#2c72ca", "#4b88d5", "#f3f8ff", "#ffe39a"),
    "indigo": ("#3a3a9c", "#4a4ab2", "#6262c0", "#f3f2ff", "#ffc9a8"),
    "violet": ("#6f2c94", "#843bab", "#9857bb", "#fcf1ff", "#ffc4dc"),
}

# A gallery capture's name, and the window and editor themes it shows
THEMES = {
    "cuttlefish": ("Cuttlefish", "Cuttlefish"),
    "kraken": ("Kraken", "Kraken"),
    "lapis": ("Lapis", "Lapis"),
    "limestone": ("Limestone", "Limestone"),
    "pocket": ("Pocket (Shell)", "Pocket"),
    "pocket-alt": ("Pocket (Shell)", "Pocket (Alt)"),
    "snooze": ("Snooze (Shell)", "Snooze"),
    "snooze-alt": ("Snooze (Shell)", "Snooze (Alt)"),
}

FONTS_CONF = """<?xml version="1.0"?>
<!DOCTYPE fontconfig SYSTEM "fonts.dtd">
<fontconfig>
  <dir>{fonts}</dir>
  <cachedir>{cache}</cachedir>
  <match target="pattern">
    <edit name="family" mode="assign" binding="strong">
      <string>Selawik</string>
    </edit>
  </match>
</fontconfig>
"""


def tab(file: str, vault: str = "this", pinned: bool = False) -> dict:
    state = {} if file.endswith(".pdf") else {
        "cursor": 0, "scrollX": 0, "scrollY": 0}
    return {"file": file, "pinned": pinned, "state": state, "vault": vault}


def workspace(*panes: list[dict]) -> dict:
    """A workspace.json with these tabs in panes side by side."""
    return {
        "main": {
            "commonDrawer": {"collapsed": False, "height": 242},
            "expanded": {
                "common": ["Story structure"],
                "this": ["Chapters", "Chapters/1-10"],
            },
            "tree": {
                "type": "split",
                "orientation": "h",
                "sizes": [620] * len(panes),
                "children": [{"type": "leaf", "active": 0, "tabs": tabs}
                             for tabs in panes],
            },
        },
        "popouts": [],
        "version": 1,
    }


CHAPTER = "Chapters/1-10/Chapter 1"
VAULT_LAYOUT = workspace([tab(CHAPTER + ".txt", pinned=True)])
SPLIT_LAYOUT = workspace(
    [tab(CHAPTER + ".txt", pinned=True)],
    [tab("Story structure/Freytag's Pyramid.pdf", "common")])
THEMES_LAYOUT = workspace(
    [tab(CHAPTER + ".md", pinned=True), tab("Notes/Pangloss, proofs.txt")])


def write_json(path: Path, value: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(value), encoding="utf-8")


def xdotool(*arguments: object) -> str:
    done = subprocess.run(["xdotool", *map(str, arguments)],
                          check=True, capture_output=True, text=True)
    return done.stdout.strip()


class Session:
    """The virtual display, and Fernanda running on it."""

    def __init__(self, work: Path, program: Path, qt: Path):
        self.work = work
        self.raw = work / "raw"
        self.program = program
        self.app = None
        self.window = ""

        fonts_conf = work / "fonts.conf"
        fonts_conf.write_text(FONTS_CONF.format(
            fonts=work / "fonts", cache=work / "font-cache"))

        # xdotool and import read it from here
        os.environ["DISPLAY"] = DISPLAY
        self.environment = os.environ | {
            "HOME": str(self.work),
            "XDG_DATA_HOME": str(self.work / ".local/share"),
            "XDG_CONFIG_HOME": str(self.work / ".config"),
            "XDG_CACHE_HOME": str(self.work / ".cache"),
            "LD_LIBRARY_PATH": str(qt / "lib"),
            "QT_PLUGIN_PATH": str(qt / "lib/qt6/plugins"),
            "QT_QPA_PLATFORM": "xcb",
            "QT_SCALE_FACTOR": str(SCALE),
            "FONTCONFIG_FILE": str(fonts_conf),
            # In the C locale, Chapter 10 sorts before Chapter 2
            "LC_ALL": "en_US.UTF-8",
        }

        # Without a window manager, windows aren't given the focus
        quiet = {"stdout": subprocess.DEVNULL, "stderr": subprocess.DEVNULL}
        self.server = subprocess.Popen(
            ["Xvfb", DISPLAY, "-screen", "0", SCREEN], **quiet)
        time.sleep(2)
        self.manager = subprocess.Popen(["openbox"], **quiet)
        time.sleep(1)

    def close(self) -> None:
        self.stop()
        self.manager.terminate()
        self.server.terminate()

    def stop(self) -> None:
        if self.app:
            self.app.terminate()
            self.app.wait()
            self.app = None

    def open(self, vault: Path, appearance: dict, layout: dict,
             size: tuple[int, int]) -> None:
        """Start Fernanda afresh on vault, looking and laid out like this."""
        self.stop()
        write_json(vault / ".fernanda/appearance.json", appearance)
        write_json(vault / ".fernanda/settings.json", {
            "spellcheck": False,
            "newFileExtension":
                ".md" if vault.parent.name == "markdown" else ".txt"})
        write_json(vault / ".fernanda/workspace.json", layout)
        write_json(self.work / ".local/share/Fernanda/fernanda.json", {
            "betaAlertMutedFor": app_version(),
            "checkForUpdates": False,
            "commonVaultPath":
                str(self.work / "Documents/Fernanda/Common Vault"),
            "vaults": [{"path": str(vault), "lastUsedEpochMs": 1,
                        "open": True}]})

        with open(self.work / "log.txt", "w") as log:
            self.app = subprocess.Popen(
                [self.program], cwd=self.work, env=self.environment,
                stdout=log, stderr=log)
        time.sleep(5)
        self.take_window(size)

    def take_window(self, size: tuple[int, int]) -> None:
        """Drive the window in front from here on."""
        self.window = xdotool("getactivewindow")
        xdotool("windowsize", self.window, *size)
        xdotool("windowmove", self.window, 0, 0)
        time.sleep(1.5)

    def click(self, place: tuple[int, int], times: int = 1) -> None:
        xdotool("mousemove", "--window", self.window, *place)
        xdotool("click", "--repeat", times, "--delay", 80, 1)
        time.sleep(1)

    def type(self, text: str) -> None:
        xdotool("type", "--delay", 15, text)

    def capture(self, name: str) -> None:
        """Save the window, without the text cursor.

        The cursor blinks, so of a few captures over a second, the one where
        the part that changes is plainest is the one without it.
        """
        xdotool("mousemove", *OUT_OF_THE_WAY)
        time.sleep(0.5)

        frames = []
        for _ in range(4):
            path = self.work / "frame.png"
            subprocess.run(["import", "-window", self.window, str(path)],
                           check=True)
            frames.append(Image.open(path).convert("RGB"))
            time.sleep(0.3)

        boxes = [ImageChops.difference(frames[0], frame).getbbox()
                 for frame in frames[1:]]
        boxes = [box for box in boxes if box]
        best = frames[0]
        if boxes:
            left, top, right, bottom = zip(*boxes)
            around = (max(0, min(left) - 14), min(top),
                      max(right) + 4, max(bottom))
            best = min(frames, key=lambda frame: sum(
                ImageStat.Stat(frame.crop(around)).var))

        output = self.raw / f"{name}.png"
        output.parent.mkdir(parents=True, exist_ok=True)
        best.save(output)
        print(output.relative_to(self.work), best.size)


def app_version() -> str:
    """The version, as Fernanda's own header has it."""
    header = (Path(__file__).resolve().parents[3] /
              "Fernanda/src/core/dist/Version.h")
    values = {}
    for line in header.read_text(encoding="utf-8").splitlines():
        words = line.split()
        if len(words) == 3 and words[0] == "#define":
            values[words[1]] = words[2].strip('"')

    version = ".".join(values[f"VERSION_{part}"]
                       for part in ("MAJOR", "MINOR", "PATCH"))
    if values["VERSION_IS_PRERELEASE"] == "1":
        version += "-" + values["VERSION_PRERELEASE_STRING"]
    return version


def capture_scenes(session: Session) -> None:
    vault = session.work / "Candide"

    for theme in ("light", "dark"):
        look = {"windowTheme": theme, "editorTheme": theme,
                "windowAccent": ACCENT, "editorAccent": ACCENT}

        session.open(vault, look, VAULT_LAYOUT, VAULT_SIZE)
        session.capture(f"vault-{theme}")

        session.click(GIT_PAGE_BUTTON)
        session.click(GIT_FIRST_FILE, times=2)
        session.click(GIT_SUMMARY)
        session.type("Give the Baron his tapestry")
        session.click(GIT_DESCRIPTION)
        session.type("And let everyone laugh at all his stories.")
        session.capture(f"git-{theme}")

        session.open(vault, look, SPLIT_LAYOUT, SPLIT_SIZE)
        session.capture(f"split-{theme}")

        session.open(vault, look, VAULT_LAYOUT, VAULT_SIZE)
        session.click(SETTINGS_BUTTON)
        session.take_window(SETTINGS_SIZE)
        session.click(SETTINGS_APPEARANCE)
        session.capture(f"settings-{theme}")


def make_rainbow(folder: Path) -> None:
    """Write RAINBOW's themes to the folder Fernanda reads custom ones from."""
    for name, colors in RAINBOW.items():
        window, editor, line, text, accent = colors
        write_json(folder / f"{name}.json", {
            "window": {"background": window, "fields": editor,
                       "text": text, "accent": accent},
            "editor": {"background": editor, "lineHighlight": line,
                       "text": text, "accent": accent}})


def capture_themes(session: Session) -> None:
    vault = session.work / "markdown/Candide"
    make_rainbow(session.work / "Documents/Fernanda/.themes")

    bands = [(f"bands/{name}", name, name, VAULT_SIZE, 15)
             for name in RAINBOW]
    windows = [(f"gallery/{name}", window, editor, GALLERY_SIZE, 14)
               for name, (window, editor) in THEMES.items()]

    for name, window, editor, size, font_size in bands + windows:
        look = {"windowTheme": "custom", "customWindowTheme": window,
                "editorTheme": "custom", "customEditorTheme": editor,
                "textFontSize": font_size}
        session.open(vault, look, THEMES_LAYOUT, size)
        session.capture(name)


def main() -> None:
    if len(sys.argv) != 4:
        sys.exit(__doc__)

    session = Session(*(Path(argument).resolve() for argument in sys.argv[1:]))
    try:
        capture_scenes(session)
        capture_themes(session)
    finally:
        session.close()


if __name__ == "__main__":
    main()
