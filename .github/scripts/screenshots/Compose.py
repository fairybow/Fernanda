#!/usr/bin/env python3
"""
Make the finished screenshots from Capture.py's, and write them over the ones
in this repository. There's one set, in two versions with the same file names:

  pages/assets/screenshots/  the plain windows
  microsoft-store/           the same pictures, on the brand gradient

Usage: Compose.py <work folder>
"""

import sys
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[3]
SITE = ROOT / "pages/assets/screenshots"
STORE = ROOT / "microsoft-store"
BACKGROUND = STORE / "GradientBackground-3840x2160.png"
LABEL_FONT = ROOT / "Fernanda/resources/fonts/literata/Literata-Regular.ttf"

# A window's rounded corners and the border inside them
CORNER_RADIUS = 20
BORDER_WIDTH = 2
BORDER_COLOR = (0x70, 0x70, 0x70)
BORDER_OPACITY = 0.42

SHADOW_COLOR = (16, 20, 40)
SHADOW_OPACITY = 0.42
SHADOW_BLUR = 60

# How far a slash leans, across for down, and where the one between light and
# dark crosses the middle of the window
SLANT = 291 / 902
LIGHT_DARK_SPLIT = 0.52

# The bands from left to right, and where each after the first starts, halfway
# down the window
BANDS = ("snooze-alt", "snooze", "limestone", "cuttlefish", "pocket",
         "pocket-alt", "lapis", "kraken")
BAND_STARTS = (800, 1045, 1285, 1520, 1755, 1980, 2205)

# The gallery, four to a row, each theme over its counterpart. The labels are a
# grey that reads on the gradient, and on a light or a dark page
GALLERY = (
    ("cuttlefish", "Cuttlefish"), ("limestone", "Limestone"),
    ("pocket", "Pocket"), ("snooze", "Snooze"),
    ("kraken", "Kraken"), ("lapis", "Lapis"),
    ("pocket-alt", "Pocket (Alt)"), ("snooze-alt", "Snooze (Alt)"),
)
GALLERY_COLUMNS = 4
GALLERY_WINDOW_WIDTH = 856
GALLERY_GAP = 64
GALLERY_ROW_GAP = 44
GALLERY_LABEL_HEIGHT = 92
GALLERY_LABEL_COLOR = (0x6E, 0x77, 0x81)

# The Store takes nothing larger than 3840 x 2160
STORE_SIZE = (3520, 1980)
STORE_SIZE_WIDE = (3840, 2160)


def rounded_mask(size: tuple[int, int], radius: int) -> Image.Image:
    """An antialiased rounded rectangle, drawn large and scaled down."""
    scale = 4
    mask = Image.new("L", (size[0] * scale, size[1] * scale), 0)
    ImageDraw.Draw(mask).rounded_rectangle(
        (0, 0, mask.width - 1, mask.height - 1), radius * scale, fill=255)
    return mask.resize(size, Image.LANCZOS)


def framed(window: Image.Image, radius: int = CORNER_RADIUS) -> Image.Image:
    """The window with its corners rounded and a thin border inside them."""
    outside = rounded_mask(window.size, radius)
    inside = Image.new("L", window.size, 0)
    inside.paste(
        rounded_mask((window.width - 2 * BORDER_WIDTH,
                      window.height - 2 * BORDER_WIDTH),
                     radius - BORDER_WIDTH),
        (BORDER_WIDTH, BORDER_WIDTH))
    border = ImageChops.subtract(outside, inside).point(
        lambda value: int(value * BORDER_OPACITY))

    result = window.copy()
    result.paste(BORDER_COLOR, mask=border)
    result = result.convert("RGBA")
    result.putalpha(outside)
    return result


def slashed(windows: list[Image.Image], starts: tuple) -> Image.Image:
    """One window cut from several, each showing from its start to the next's."""
    scale = 3
    result = windows[0].copy()
    width, height = result.size
    lean = height * SLANT

    for window, start in zip(windows[1:], starts, strict=True):
        mask = Image.new("L", (width * scale, height * scale), 0)
        ImageDraw.Draw(mask).polygon(
            [((start + lean / 2) * scale, 0),
             (mask.width, 0),
             (mask.width, mask.height),
             ((start - lean / 2) * scale, mask.height)],
            fill=255)
        result.paste(window, mask=mask.resize(result.size, Image.LANCZOS))

    return result


def gallery(windows: list[Image.Image]) -> Image.Image:
    """The GALLERY's windows with their names under them, on transparency."""
    width = GALLERY_WINDOW_WIDTH
    height = round(width * windows[0].height / windows[0].width)
    column_width = width + GALLERY_GAP
    row_height = height + GALLERY_LABEL_HEIGHT + GALLERY_ROW_GAP
    rows = len(GALLERY) // GALLERY_COLUMNS

    canvas = Image.new("RGBA", (GALLERY_COLUMNS * column_width - GALLERY_GAP,
                                rows * row_height - GALLERY_ROW_GAP))
    draw = ImageDraw.Draw(canvas)
    font = ImageFont.truetype(str(LABEL_FONT), 44)

    for index, (window, (_, label)) in enumerate(
            zip(windows, GALLERY, strict=True)):
        row, column = divmod(index, GALLERY_COLUMNS)
        x = column * column_width
        y = row * row_height
        small = window.resize((width, height), Image.LANCZOS)
        canvas.paste(framed(small, radius=14), (x, y))
        draw.text((x + width / 2, y + height + 56), label, font=font,
                  fill=GALLERY_LABEL_COLOR, anchor="mm")

    return canvas


def on_gradient(picture: Image.Image) -> Image.Image:
    """The picture centered on the brand gradient, over its shadow."""
    size = STORE_SIZE_WIDE if picture.width > 2500 else STORE_SIZE
    canvas = Image.open(BACKGROUND).convert("RGB")
    canvas = canvas.resize(size, Image.LANCZOS).convert("RGBA")
    x = (size[0] - picture.width) // 2
    y = (size[1] - picture.height) // 2 - 14

    shadow = Image.new("L", size, 0)
    shadow.paste(
        picture.getchannel("A").point(
            lambda value: int(value * SHADOW_OPACITY)),
        (x, y + int(SHADOW_BLUR * 0.45)))
    layer = Image.new("RGBA", size, (*SHADOW_COLOR, 255))
    layer.putalpha(shadow.filter(ImageFilter.GaussianBlur(SHADOW_BLUR)))

    canvas.alpha_composite(layer)
    canvas.alpha_composite(picture, (x, y))
    return canvas.convert("RGB")


def make_pictures(raw_folder: Path) -> dict[str, Image.Image]:
    """The whole set, by file name, numbered in the Store's upload order."""

    def raw(name: str) -> Image.Image:
        return Image.open(raw_folder / f"{name}.png").convert("RGB")

    def light_dark(scene: str) -> Image.Image:
        light = raw(f"{scene}-light")
        return slashed([light, raw(f"{scene}-dark")],
                       (light.width * LIGHT_DARK_SPLIT,))

    bands = slashed([raw(f"bands/{name}") for name in BANDS], BAND_STARTS)

    return {
        "01-WindowComposite.png": framed(light_dark("vault")),
        "02-ThemesComposite.png": framed(bands),
        "03-VaultLight.png": framed(raw("vault-light")),
        "04-VaultDark.png": framed(raw("vault-dark")),
        "05-SplitLight.png": framed(raw("split-light")),
        "06-SplitDark.png": framed(raw("split-dark")),
        "07-GitComposite.png": framed(light_dark("git")),
        "08-SettingsLight.png": framed(raw("settings-light")),
        "09-SettingsDark.png": framed(raw("settings-dark")),
        "10-ThemesGallery.png": gallery(
            [raw(f"gallery/{name}") for name, _ in GALLERY]),
    }


def main() -> None:
    if len(sys.argv) != 2:
        sys.exit(__doc__)

    pictures = make_pictures(Path(sys.argv[1]).resolve() / "raw")

    # Clear out the old set, so a picture dropped or renamed is gone from both
    for old in [*SITE.glob("*.png"), *STORE.glob("[0-9][0-9]-*.png")]:
        old.unlink()

    for name, picture in pictures.items():
        picture.save(SITE / name)
        on_gradient(picture).save(STORE / name)


if __name__ == "__main__":
    main()
