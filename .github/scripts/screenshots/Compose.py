#!/usr/bin/env python3
"""
Make the finished screenshots from Capture.py's, and write them over the ones
in this repository: pages/assets/screenshots/ and microsoft-store/. A few that
neither uses go in <work folder>/extras.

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

SCENES = ("vault", "split", "git", "settings")

# A window's rounded corners and the border inside them
CORNER_RADIUS = 20
BORDER_WIDTH = 2
BORDER_COLOR = (0x70, 0x70, 0x70)
BORDER_OPACITY = 0.42

SHADOW_COLOR = (16, 20, 40)
SHADOW_OPACITY = 0.42

# How far a slash leans, across for down, and where the one between light and
# dark crosses the middle of the window
SLANT = 291 / 902
LIGHT_DARK_SPLIT = 0.52

# The bands from left to right, and where each after the first starts, halfway
# down the window
BANDS = ("snooze-alt", "snooze", "limestone", "cuttlefish", "pocket",
         "pocket-alt", "lapis", "kraken")
BAND_STARTS = (800, 1045, 1285, 1520, 1755, 1980, 2205)

# The gallery, four to a row, each theme over its counterpart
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
GALLERY_LABEL_COLOR = (0x29, 0x36, 0x42)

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


def place(canvas: Image.Image, window: Image.Image, x: int, y: int,
          blur: int) -> None:
    """Put a framed window on the canvas, over its shadow."""
    shadow = Image.new("L", canvas.size, 0)
    shadow.paste(
        window.getchannel("A").point(
            lambda value: int(value * SHADOW_OPACITY)),
        (x, y + int(blur * 0.45)))
    layer = Image.new("RGBA", canvas.size, (*SHADOW_COLOR, 255))
    layer.putalpha(shadow.filter(ImageFilter.GaussianBlur(blur)))
    canvas.alpha_composite(layer)
    canvas.alpha_composite(window, (x, y))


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


def on_gradient(window: Image.Image) -> Image.Image:
    size = STORE_SIZE_WIDE if window.width > 2500 else STORE_SIZE
    canvas = Image.open(BACKGROUND).convert("RGB")
    canvas = canvas.resize(size, Image.LANCZOS).convert("RGBA")
    place(canvas, framed(window),
          (size[0] - window.width) // 2,
          (size[1] - window.height) // 2 - 14,
          blur=60)
    return canvas.convert("RGB")


def on_transparency(window: Image.Image) -> Image.Image:
    canvas = Image.new("RGBA", (window.width + 288, window.height + 288))
    place(canvas, framed(window), 144, 124, blur=45)
    return canvas


def gallery(windows: dict[str, Image.Image]) -> Image.Image:
    canvas = Image.open(BACKGROUND).convert("RGBA")
    draw = ImageDraw.Draw(canvas)
    font = ImageFont.truetype(str(LABEL_FONT), 44)

    first = next(iter(windows.values()))
    width = GALLERY_WINDOW_WIDTH
    height = round(width * first.height / first.width)
    row_height = height + GALLERY_LABEL_HEIGHT + GALLERY_ROW_GAP
    left = (canvas.width - GALLERY_COLUMNS * width -
            (GALLERY_COLUMNS - 1) * GALLERY_GAP) // 2
    top = (canvas.height - 2 * row_height + GALLERY_ROW_GAP) // 2 + 14

    for index, (name, label) in enumerate(GALLERY):
        row, column = divmod(index, GALLERY_COLUMNS)
        x = left + column * (width + GALLERY_GAP)
        y = top + row * row_height
        small = windows[name].resize((width, height), Image.LANCZOS)
        place(canvas, framed(small, radius=14), x, y, blur=30)
        draw.text((x + width / 2, y + height + 56), label, font=font,
                  fill=GALLERY_LABEL_COLOR, anchor="mm")

    return canvas.convert("RGB")


def main() -> None:
    if len(sys.argv) != 2:
        sys.exit(__doc__)

    work = Path(sys.argv[1]).resolve()
    extras = work / "extras"
    extras.mkdir(exist_ok=True)

    def raw(name: str) -> Image.Image:
        return Image.open(work / f"raw/{name}.png").convert("RGB")

    light = {scene: raw(f"{scene}-light") for scene in SCENES}
    dark = {scene: raw(f"{scene}-dark") for scene in SCENES}
    slash = {scene: slashed([light[scene], dark[scene]],
                            (light[scene].width * LIGHT_DARK_SPLIT,))
             for scene in SCENES}
    bands = slashed([raw(f"bands/{name}") for name in BANDS], BAND_STARTS)

    for scene in SCENES:
        framed(light[scene]).save(SITE / f"{scene}-light.png")
        framed(dark[scene]).save(SITE / f"{scene}-dark.png")
        framed(slash[scene]).save(extras / f"{scene}-composite.png")
    framed(bands).save(SITE / "themes.png")
    on_transparency(slash["vault"]).save(SITE / "window-composite.png")
    on_transparency(bands).save(SITE / "themes-composite.png")

    # In the order they're uploaded (microsoft-store/MicrosoftStoreListing.md)
    on_gradient(slash["vault"]).save(STORE / "01-WindowComposite.png")
    on_gradient(bands).save(STORE / "02-ThemesComposite.png")
    on_gradient(light["vault"]).save(STORE / "03-VaultLight.png")
    on_gradient(dark["vault"]).save(STORE / "04-VaultDark.png")
    on_gradient(light["split"]).save(STORE / "05-SplitLight.png")
    on_gradient(dark["split"]).save(STORE / "06-SplitDark.png")
    on_gradient(slash["git"]).save(STORE / "07-GitComposite.png")
    on_gradient(light["settings"]).save(STORE / "08-SettingsLight.png")
    on_gradient(dark["settings"]).save(STORE / "09-SettingsDark.png")
    gallery({name: raw(f"gallery/{name}") for name, _ in GALLERY}).save(
        STORE / "10-ThemesGallery.png")

    on_gradient(slash["split"]).save(extras / "SplitComposite-Store.png")
    on_gradient(slash["settings"]).save(extras / "SettingsComposite-Store.png")


if __name__ == "__main__":
    main()
