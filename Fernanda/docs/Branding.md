# Branding

Fernanda's icon, colors, banner, and screenshots, and how the icon files are made. For the app's own look (its style and palette roles), see "The style" in [Architecture.md](Architecture.md).

## The icon

A ring, drawn in `resources/icons/designs/Fernanda.svg`.

- **Canvas**: 640 × 640
- **Outer circle**: radius 288, centered at (320, 320)
- **Inner circle** (the hole): radius 160, centered at (320, 320)

Only the ring on the canvas is exported. The first icon, a flat orange ring (`#FF7900`), is kept in the SVG off the canvas, locked, as the template and a reminder of the plain first design.

### Fill

A linear gradient from the ring's top-left edge to its bottom-right edge, from (116.35, 116.35) to (523.65, 523.65), where a 45° line meets the outer circle. The colors are old Fernanda's "pastels", spaced as its color bar spaced them: short ends, and a long blend from sky blue to periwinkle across the middle.

| Offset | Color |
|---|---|
| 0 | `#7CE1F9` |
| 25% | `#3BB0F3` |
| 75% | `#9194F2` |
| 100% | `#F9B3F9` |

### Fill options

The same four colors can be spaced three ways. [FillOptions.png](../resources/icons/designs/FillOptions.png) shows each with the Deep periwinkle and Dark gradient strokes, at 16, 32, 64, and 130 px on light and dark.

| Layout | Offsets | How it reads |
|---|---|---|
| **Old bar** (in use) | 0, 25%, 75%, 100% | Sky blue fades into periwinkle across the whole middle, as old Fernanda's color bar did |
| Even | 0, 33%, 67%, 100% | Each color gets an equal share; the most varied of the three |
| Held periwinkle | 0, 25%, 50%, 75%, 100%, with `#9194F2` at both 50% and 75% | A flat periwinkle band across the lower right; the most purple of the three |

At 16–32 px all three average out to nearly the same blue-violet; the difference shows from 64 px up.

### Stroke

The Dark gradient below, 12.8 wide, on both edges of the ring: each color is a darker version of the fill color at the same offset, so the stroke reads as the ring's own edge rather than an outline. Its stops and end points are the fill's.

| Offset | Color |
|---|---|
| 0 | `#2A9AC8` |
| 25% | `#1A7FC4` |
| 75% | `#5A5EC8` |
| 100% | `#C46AC8` |

A stroke is centered on its edge, so it also makes the ring slightly wider than its circles: outer edge about 294, hole about 154.

### Stroke options

The options tried, at the same width. [StrokeOptions.png](../resources/icons/designs/StrokeOptions.png) shows each at 16, 32, 64, and 140 px on light and dark, over the held-periwinkle fill.

| Option | Stroke | How it reads |
|---|---|---|
| Pale | `#DCE7FF` | A rim on dark; almost gone on white |
| White 60% | `#FFFFFF` at 60% opacity | Like Pale, a little cleaner on dark |
| Deep periwinkle | `#5A5EC8` | Shows on both; one flat color around the ring, which reads as drawn on where it meets the cyan |
| **Dark gradient** (in use) | Below | Shows on both; follows the fill, so it reads as the ring's own edge |
| Light gradient | Below | A rim on dark; soft on white |
| Navy 35% | `#141E50` at 35% opacity | Crisp on white; gone on dark |

A gradient stroke has a color for each fill color, at the fill's offsets, along the fill's line from (116.35, 116.35) to (523.65, 523.65). If the stroke's stops or end points differ from the fill's, its colors change in different places and the edge stops tracking the fill.

| Fill | Dark gradient | Light gradient |
|---|---|---|
| `#7CE1F9` | `#2A9AC8` | `#C8F3FF` |
| `#3BB0F3` | `#1A7FC4` | `#A8DCFF` |
| `#9194F2` | `#5A5EC8` | `#CFD0FF` |
| `#F9B3F9` | `#C46AC8` | `#FFE0FF` |

With the held-periwinkle fill, a gradient stroke holds its third color across 50% and 75% too.

A stroke lighter than the background disappears on white, and one darker than the background disappears on dark. The Dark gradient is darker than the fill and lighter than a dark background, so it shows on both; its third color is the Deep periwinkle.

### Making the icon files

Drag `Fernanda.svg` onto `resources/icons/designs/DragForIconsFromSVG.bat`. It writes every PNG size, `Fernanda.ico`, and `Fernanda.icns` into `resources/icons/`, over the files already there; the website's icons into `pages/assets/`; and the Microsoft Store package's images into `.github/msix/Assets/`. Git's diff shows what changed.

- ImageMagick renders the PNGs and the `.ico`. The script installs it with winget if it's missing.
- ImageMagick can't write `.icns`, so `MakeIcns.ps1` packs the PNGs into one. An `.icns` holds PNGs unchanged, so it needs nothing else installed.
- The website's `icon-32.png`, `icon-64.png`, and `icon-256.png` are copies of the PNGs of those sizes, made in the same run. The site is published from `pages/` alone, so it can't use the files in `resources/icons/` directly.
- `MakeMsixAssets.ps1` renders the Store package's tile, Store logo, and scaled app icon, which have no matching size here. It can also be run on its own. The package's fixed-size app icons are the PNGs in `resources/icons/`, copied in when the package is built.

## The banner

Made in Krita from `resources/banner/GitHubSocialBanner.kra`, with its backgrounds beside it, and exported to `pages/assets/banner.jpg`. The website uses that file as its link preview image (`og:image`), and the same file is uploaded by hand as GitHub's social preview, under the repo's Settings → Social preview; GitHub doesn't read it from the repo.

- **Size**: 1280 × 640
- **Background**: `BG4.png`, a dark slate gradient from `#293642` at the top-left to `#181C27` at the bottom-right. `BG1`–`BG3` are the alternatives kept in the file
- **Typeface**: Literata, for both the name and the tagline
- **Name**: `#FAF6EE`
- **Tagline**: `#ECE5D8`
- **Icon**: `Fernanda-2048.png`, scaled

Everything is centered horizontally, with the ring at the middle of the canvas.

## The Microsoft Store badge

The website links to the Store listing with Microsoft's official badges, downloaded from Microsoft's badge generator and kept as Microsoft provides them in `pages/assets/microsoft-store/`: `badge-black.svg` for the light scheme and `badge-white.svg` for the dark one. The site serves its own copies rather than Microsoft's hosted ones, so a visit loads nothing from Microsoft.

## Screenshots

Made by the scripts in [`.github/scripts/screenshots/`](../../.github/scripts/screenshots), whose README says how to run them again.

They're taken of the Candide sample vault at twice its size (`QT_SCALE_FACTOR=2`), so they stay sharp on any display. They're captures of the Linux build, without a title bar, since that belongs to the desktop. The interface is in Selawik, Microsoft's open font made to match Segoe UI, and the accent is Windows' default blue, `#0078D4`. Each window then gets corners rounded with a 20 px radius, and a 2-pixel border in grey `#707070` at 42% opacity, both anti-aliased.

**There is one set of pictures, kept in two versions with the same file names.** A picture is never in one folder and not the other, and the background is the only difference. `Compose.py` writes both from one list, so they're always made together.

The set is four scenes (the vault, two panes, the Git page, and Settings), each in light and in dark, and two pictures of the custom themes.

- **`pages/assets/screenshots/`** holds the plain windows, on transparency, for the website and the README. Both show a scene in the visitor's own scheme, light or dark
- **`microsoft-store/`**, at the top of the repository, holds the same pictures on the brand gradient, with a soft shadow, beside the listing's logos. They're numbered in upload order, and [MicrosoftStoreListing.md](../../microsoft-store/MicrosoftStoreListing.md) says what each one shows
- **The bands** (`02-ThemesComposite.png`) are a rainbow from red to violet, to show that a theme can be any colors. Their themes are real ones, made for the picture. They don't come with Fernanda, so the picture doesn't go out of date when its own themes change, but anyone can use them: they're in [`rainbow-themes/`](../../.github/scripts/screenshots/rainbow-themes), linked from [Features.md](Features.md#making-a-theme) and the README. `Capture.py` has the same colors in `RAINBOW`, so change both together. The captures have the same Markdown chapter, the same size, and the same scroll position, so the text runs unbroken from band to band
- **The gallery** (`10-ThemesGallery.png`) shows some of the themes that come with Fernanda, with the same chapter. The Pocket and Snooze themes have their Shell around them
- **`microsoft-store/GradientBackground-3840x2160.png`** is the background behind them: the icon's fill colors and stops along the canvas's diagonal, from the top-left corner to the bottom-right, mixed 80% toward white. The gradient follows the canvas's proportions, so the image can be resized to any canvas, even of another shape
