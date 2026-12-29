<h1 align="center">
    <img src="Fernanda/resources/icons/Fernanda-128.png" alt="" width="128">
    <br>
    Fernanda
</h1>
<p align="center">
    <b>A plain-text writing app for fiction, poetry, and long projects</b>
    <br>
    Obsidian-style vaults. Your files stay plain text, on disk.
</p>
<p align="center">
    <a href="LICENSE"><img src="https://img.shields.io/badge/GPL%203-red.svg?style=flat-square" alt="GPL 3 license"></a>
    <a href="https://qt.io/"><img src="https://img.shields.io/badge/Qt%206.11-brightgreen?style=flat-square" alt="Qt-6.11"></a>
    <a href="https://github.com/fairybow/Fernanda/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/fairybow/Fernanda/ci.yml?branch=main&style=flat-square&label=CI" alt="CI status"></a>
    <br>
    <a href="https://github.com/fairybow/Fernanda/releases"><img src="https://img.shields.io/github/v/tag/fairybow/Fernanda?sort=semver&style=flat-square&label=release" alt="Latest release"></a>
    <a href="https://github.com/fairybow/Fernanda/releases"><img src="https://img.shields.io/badge/Windows%20|%20macOS%20|%20Linux-grey.svg?style=flat-square" alt="Platforms: Windows, macOS, Linux"></a>
    <br>
    <a href="https://github.com/fairybow/Fernanda/releases"><b>Download</b></a> •
    <a href="#coming-from-obsidian"><b>Coming from Obsidian?</b></a> •
    <a href="Fernanda/docs/Features.md"><b>Features</b></a> •
    <a href="Fernanda/docs"><b>Documentation</b></a>
</p>
<p align="center">
    &nbsp
    <br>
    <picture>
        <source srcset="pages/assets/screenshots/03-VaultDark.png" media="(prefers-color-scheme: dark)">
        <img src="pages/assets/screenshots/01-VaultLight.png" alt="Fernanda's window: a file tree of chapters and notes on the left, and the first chapter of Candide open in a tab on the right" width="720">
    </picture>
    <br>
    &nbsp
</p>

## About

I'm a writer, and Fernanda is a personal project: the writing app I've wanted for myself.

Its design is based on [Obsidian](https://obsidian.md/), where a vault is just a folder on your computer. But Fernanda is meant for writing projects (novels, poetry, collections), and everything you write stays in plain-text files you own and can open in any editor.

Fernanda is early in development, and more features are planned. I expect to keep working on it for a long time.

> [!WARNING]
> Fernanda hasn't reached 1.0 yet. Keep regular backups of your work.

*Fernanda is an independent project and isn't affiliated with or endorsed by Obsidian.*

## Features

- **A vault is a folder.** Open any folder as a vault. Fernanda adds one hidden folder for its settings and leaves the rest alone
- **No Save command.** Every file exists on disk from the moment it's created, and changes are written as you type
- **Your text is written back as it was read.** Line endings, byte order marks, no-break spaces, and other special characters are preserved
- **Tabs, split panes, and pop-out windows.** The same file can be open in any number of them, in sync, with one undo history
- **A Common Vault** shared by every project, for templates, notes, and reference material
- **A file tree and Go to File** (Ctrl+O), with drag-and-drop moves and delete-to-trash
- **Markdown and Fountain, styled as you write.** Headings, emphasis, code, and links in Markdown, and scene headings, character cues, and transitions in a screenplay, show their formatting in place, with their marks left in view, faded. Ctrl+click follows a Markdown link
- **Find and replace** in a file, with match case and whole word
- **Spellcheck** as you write, with suggestions and a dictionary of your own words for each vault. US and British English are bundled, and other Hunspell dictionaries can be added
- **Changes made elsewhere are picked up.** A file edited in another program, by Git, or by a sync client reloads in place, as one undo step
- **Git, built in,** for a vault in a Git repository: see what's changed, with each changed word marked, then commit, discard, switch and make branches, and sync with the remote, as GitHub Desktop does. It uses the Git on your computer, and reaches the remote only when you click
- **A focus timer** for writing in focus periods, with a short break after each and a longer one after several
- **Writing history** for each vault: words written, net words, and time spent writing, today and over the vault's life, added up from every computer the vault is synced to
- **Themes for the window and the editor,** matched or mixed, for each vault: your system's light or dark mode, either one always, or a custom theme. Several come with Fernanda, and you can [make your own](#making-a-theme). Each part has an accent color too
- **PDFs and images** open read-only beside your text. PDFs are recolored to match a dark editor theme, or, if you like, to take on a custom theme's colors
- **Typing helpers** that pair brackets and quotes, and let you step past a closing one with a second space
- **A word counter**, bundled fonts for prose, and settings kept per vault
- **English and Spanish,** with Spanish still a draft

Fernanda edits plain text: styling is only how a file is shown, and the file is written back exactly as you typed it. There are no wikilinks, backlinks, tags, or metadata.

The full list is in [Features.md](Fernanda/docs/Features.md), and what's planned is in [Future.md](Fernanda/docs/Future.md).

## Coming from Obsidian?

Fernanda works the way Obsidian does wherever it can, so vaults, tabs, splits, Go to File, and the settings will feel familiar. Where it differs, it's mostly because it's built for long-form prose in plain text:

- **`.txt` is a first-class file type,** and the default for new files. Obsidian doesn't open `.txt` at all
- **A Common Vault shared by every project,** for templates, notes, and research you want in reach whatever you're working on. Every window shows it in a drawer under its own files, and a Common Vault file open in two windows stays in sync as you type. Obsidian vaults can't share files, short of the symlinks its help advises against
- **Your files come back exactly as they went in.** Line endings are kept as they were (Obsidian rewrites them to LF), along with byte order marks, no-break spaces, and other special characters
- **A failed save doesn't lose your work.** Fernanda asks before closing the window, and can keep a copy of what wasn't saved. Obsidian shows a notice and closes
- **Bold and italic for the text font,** since a plain-text file has no emphasis of its own, and **a margin setting** in place of "Readable line length," with a switch to turn wrapping off
- **Markdown's marks stay in view,** faded, as in Obsidian's Source mode, and styling can be switched off. Converting a file between plain text and Markdown is built in
- **Fountain screenplays are styled** as you write, with a font of their own. Obsidian needs a community plugin to open them
- **Find has Match case and Whole word,** and its highlights stay while you edit
- **Go to File lists every file** with nothing typed, the recent ones first
- **Git is built in,** working as GitHub Desktop does: what's changed and its diffs in the sidebar and tabs, commits, branches, and syncing. In Obsidian, Git takes the community plugin Obsidian Git
- **Stepping past closing punctuation:** a second space before a closing bracket or quote moves past it, and the comma or period after goes before the space
- **The window and the page have a theme each,** so a dark window can hold a light page. A theme is a few colors in a file, not a style sheet
- **Images zoom** like PDFs, and TIFF images open
- **Free and open source** under the GPL, and a native desktop app built with Qt, not Electron

There's more, and the full list is in [Features.md](Fernanda/docs/Features.md#differences-from-obsidian).

## Installing

Download the latest build for Windows, macOS, or Linux from [Releases](https://github.com/fairybow/Fernanda/releases). Each release's notes cover installing, updating, and uninstalling. Fernanda tells you when a newer version is out, and links you to it. You can turn that off when installing on Windows, or in Settings → General.

Fernanda is also in the [Microsoft Store](https://apps.microsoft.com/detail/9NJMQV8QR056) for Windows. Buying it there supports Fernanda, and the Store keeps it up to date instead of Fernanda checking GitHub.

The builds are unsigned, so Windows and macOS will warn you the first time you run one. The macOS and Linux builds aren't well tested yet.

If something doesn't work, or you'd like Fernanda to do something it doesn't, please [open an issue](https://github.com/fairybow/Fernanda/issues/new/choose).

## Making a theme

<p align="center">
    <img src="pages/assets/screenshots/02-ThemesComposite.png" alt="One window cut into diagonal bands, each in its own custom theme, in a rainbow from red to violet" width="720">
</p>

A theme is a `.json` file of colors, named for the theme. To make one called Moss:

1. In Settings → Appearance, click **Show folder**. It opens `Documents/Fernanda/.themes`, and makes it the first time
2. Save this there as `Moss.json`:

```json
{
    "window": {
        "background": "#20281f",
        "text": "#d8e0cc",
        "accent": "#a3c585"
    },
    "editor": {
        "background": "#2a3428",
        "text": "#d8e0cc",
        "accent": "#a3c585"
    }
}
```

3. Back in Settings → Appearance, choose **Custom** for the window, the editor, or both, and pick Moss from the list

Leave the file open in an editor and keep changing it. **Fernanda shows the new colors each time you save,** with no restart, in every vault that uses the theme.

Each section needs only a `background` and a `text`, and a theme can have just one of the two sections. [Features.md](Fernanda/docs/Features.md#custom-themes) lists every color you can set, and what's used for each one you leave out.

The themes in the rainbow above don't come with Fernanda, but they're [here to download](.github/scripts/screenshots/rainbow-themes), to use or to start your own from.

These are some of the themes that come with Fernanda. The Pocket and Snooze themes are shown with their Shell, a theme for the window around them:

<p align="center">
    <img src="pages/assets/screenshots/10-ThemesGallery.png" alt="Eight windows, each in a custom theme, with its name under it: Cuttlefish, Limestone, Pocket, Snooze, Kraken, Lapis, Pocket (Alt), and Snooze (Alt)">
</p>

## Privacy

Fernanda never sends your writing anywhere on its own. The only thing it sends unasked is the update check, a request to GitHub for the list of releases. If you use the Git page, your commits go to your repository's remote, and only when you click its sync button. The [privacy statement](PRIVACY.md) has the details.

## Building

You'll need:

- CMake 3.21 or later
- A C++20 compiler: MSVC 2022, GCC 13, or Apple Clang
- Qt 6.7 or later, with the Qt PDF and Qt Image Formats modules. Fernanda is developed on Qt 6.11

Clone with submodules, since [Coco](https://github.com/fairybow/Coco) (Fernanda's support library), [Hunspell](https://github.com/hunspell/hunspell), and [miniz](https://github.com/richgel999/miniz) are submodules:

```
git clone --recurse-submodules https://github.com/fairybow/Fernanda
cd Fernanda
```

Then configure, build, and run the tests. Point `CMAKE_PREFIX_PATH` at your Qt kit:

```
cmake -B build -S Fernanda -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/path/to/Qt/6.11.2/gcc_64
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

On Windows, with Visual Studio's generator, the configuration is chosen at build time:

```
cmake -B build -S Fernanda -DCMAKE_PREFIX_PATH=C:/Qt/6.11.2/msvc2022_64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

On Linux you'll also need the usual Qt build dependencies. On Ubuntu:

```
sudo apt-get install libxcb1-dev libx11-xcb-dev libxkbcommon-dev libgl1-mesa-dev
```

Pass `-DAPP_BUILD_TESTS=OFF` to skip building the tests.

## Support

I enjoy working on Fernanda, and I'm genuinely grateful for any support. You can give on [Ko-fi](https://ko-fi.com/fairybow) or [Buy Me a Coffee](https://buymeacoffee.com/fairybow).

Please also consider donating to [United24 🇺🇦](https://u24.gov.ua/) to help defend Ukraine. Civilians there are under attack every day.
