# Making the screenshots

These scripts make every screenshot on the website, in the README, and in the Microsoft Store listing, by running Fernanda on a virtual display. [Branding.md](../../../Fernanda/docs/Branding.md) describes how the pictures look and where each one goes.

They run on Linux only. Claude made them, and can run them again: ask for new screenshots, and point it here.

| File | What it does |
| --- | --- |
| `MakeVaults.py` | Makes the sample vaults: *Candide* in plain text, with a revision under way in Git, and again in Markdown |
| `Capture.py` | Opens Fernanda in each layout and each theme pictured, and captures the window. Makes the rainbow's themes first |
| `Compose.py` | Rounds the corners, cuts the diagonal bands, adds shadows and the gradient, and writes the files into the repository |
| `ThemesChapter.md` | The chapter in the theme pictures, with some of everything Markdown styles |
| `FreytagsPyramid.pdf` | The PDF beside the draft in the split picture, made for it |

## What's needed

- Fernanda, built for Linux, and the Qt it was built with. `Capture.py` expects Qt laid out as conda-forge has it, with its plugins in `lib/qt6/plugins`. conda-forge's `qt6-main` and `qt6-webengine` (which carries Qt PDF) are enough, and need no Qt account
- `Xvfb`, `openbox`, `xdotool`, and ImageMagick, from the system's packages, and Pillow, from pip
- *Candide*'s text, which is in the public domain, from Project Gutenberg's copy on GitHub
- [Selawik](https://github.com/microsoft/Selawik), Microsoft's open font made to match Segoe UI

## Running them

The work folder starts empty. Settings shows its path in a picture, so it's `/home/candide`. From the top of the repository:

```
S=.github/scripts/screenshots
W=/home/candide

mkdir -p $W/fonts
curl -L -o $W/19942.txt https://raw.githubusercontent.com/GITenberg/Candide_19942/master/19942.txt
curl -L -o $W/selawik.zip https://github.com/microsoft/Selawik/releases/download/1.01/Selawik_Release.zip
unzip -j $W/selawik.zip '*.ttf' -d $W/fonts

python3 $S/MakeVaults.py $W $W/19942.txt
python3 $S/Capture.py $W /path/to/build/Fernanda /path/to/qt
python3 $S/Compose.py $W
```

`Capture.py` takes about four minutes. **Look through `raw/` before running `Compose.py`:** the clicks are at fixed places in the window, so a change to the sidebar or to Settings can make one miss. The places are constants at the top of `Capture.py`.

**`Compose.py` writes one set of pictures to two folders:** the plain windows to `pages/assets/screenshots/`, and the same pictures on the gradient to `microsoft-store/`, under the same names. It deletes the old set from both first. Keep it that way: the two folders always hold the same pictures.

With nothing changed in Fernanda, the pictures come out the same to the byte, so whatever Git lists as changed really looks different.

## Changing them

- **To put another of Fernanda's themes in the gallery,** add it to `THEMES` in `Capture.py` and `GALLERY` in `Compose.py`
- **The bands' colors** are in `RAINBOW` in `Capture.py`. They're themes made for the picture, not ones that come with Fernanda. To add or remove one, change `BANDS` and `BAND_STARTS` in `Compose.py` too
- **A new scene** goes in `capture_scenes` in `Capture.py`, and in `make_pictures` in `Compose.py`, which puts it in both folders. The Store takes ten pictures at most, and there are ten, so a new one replaces another
- **Every picture is taken at twice its size,** so sizes and places are in real pixels: a window 1240 wide on screen is 2480 here
- **Text runs unbroken from band to band** only while each capture has the same size, the same text, and the same scroll position
