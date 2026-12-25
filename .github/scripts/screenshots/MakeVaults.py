#!/usr/bin/env python3
"""
Make the sample vaults the screenshots are taken of, in the work folder:

  Candide/           plain text, all thirty chapters, in a Git repository with
                     a revision under way for the Git page to show
  markdown/Candide/  the same in Markdown, for the theme pictures
  Documents/         where Fernanda looks for its Common Vault, with one in it

Usage: MakeVaults.py <work folder> <Candide's text, 19942.txt>
"""

import re
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
CHAPTER_COUNT = 30

# Words to capitalize again in the chapter titles, which the book has in
# capitals throughout
NAMES = [
    "Candide", "Westphalia", "Pangloss", "Cunegonde", "Martin", "Cacambo",
    "Baron", "El Dorado", "Paris", "Venice", "Constantinople", "Surinam",
    "Bulgarians", "Oreillons", "James", "Anabaptist", "Portuguese", "Cadiz",
    "Jesuits", "Paraguay", "Inquisitor", "Jew", "Pococurante", "Venetian",
    "Giroflee", "France", "England", "Old Woman",
]

# The last draft of Chapter 1, as what each phrase of the finished text was
CHAPTER_1_DRAFT = [
    ("whom nature had endowed with the most gentle manners",
     "whom nature had given very gentle manners"),
    ("His countenance was a true picture of his soul. He combined a true "
     "judgment",
     "You could read his soul in his face. He combined good judgment"),
    ("by a good, honest gentleman", "by a gentleman"),
    ("had not only a gate, but windows. His great hall, even, was hung with "
     "tapestry.",
     "had a gate and windows."),
    ("laughed at all his stories", "laughed at his jokes"),
]

NOTES = {
    "Notes/Characters.txt":
        "Candide: good judgment, simple spirit\n"
        "Cunegonde: seventeen, and the reason for everything\n"
        "Pangloss: professor, oracle, optimist\n"
        "Martin: Pangloss, inside out\n"
        "Cacambo: the only one who gets anything done\n",
    "Notes/Pangloss, proofs.txt":
        "Noses were made for spectacles, and thus we have spectacles.\n"
        "Legs were made for stockings, and we have stockings.\n",
    "Notes/Timeline.txt":
        "The castle, the Bulgars, Lisbon, the crossing, El Dorado, Surinam, "
        "Paris, Venice, the garden.\n",
    "Drafts/Cut scenes.txt": "Pangloss explains the weather.\n",
    "Drafts/Ending, first try.txt":
        "They sold the farm and went back to Westphalia, where nothing had "
        "changed.\n",
    "Research/Leibniz.txt": "The best of all possible worlds: Theodicy, 1710.\n",
    "Research/Lisbon earthquake.txt":
        "1 November 1755, about 9:40 in the morning, All Saints' Day.\n",
}

COMMON_NOTES = {
    "Revision checklist.txt": "Read it aloud.\n",
    "Story structure/Three acts.txt": "Setup\nConfrontation\nResolution\n",
    "Story structure/The hero's journey.txt":
        "Departure\nInitiation\nReturn\n",
    "Templates/Character questions.txt":
        "What does she want?\nWhat is she wrong about?\n",
}


def write(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8", newline="\n")


def roman(number: int) -> str:
    ones = ["", "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX"]
    return "X" * (number // 10) + ones[number % 10]


def title_case(title: str) -> str:
    title = title.rstrip(".").capitalize()
    for name in NAMES:
        title = re.sub(rf"\b{name}\b", name, title, flags=re.IGNORECASE)
    return title


def read_chapters(book: Path) -> list[list[str]]:
    """Each chapter as its title and paragraphs, one line apiece."""
    text = book.read_text(encoding="latin-1").replace("\r", "")
    first_title = text.index("\nHOW CANDIDE WAS BROUGHT UP")
    text = text[text.rindex("\nI\n", 0, first_title):]
    text = text[:text.index("\nFOOTNOTES")]

    headings = []
    end = 0
    for number in range(1, CHAPTER_COUNT + 1):
        heading = re.compile(rf"\n{roman(number)}\n").search(text, end)
        if not heading:
            sys.exit(f"No heading for chapter {number} in {book}")
        headings.append(heading)
        end = heading.end()

    chapters = []
    starts = [heading.start() for heading in headings] + [len(text)]
    for heading, next_start in zip(headings, starts[1:]):
        paragraphs = []
        for block in re.split(r"\n\s*\n", text[heading.end():next_start]):
            line = re.sub(r"\s*\n\s*", " ", block).strip()
            line = re.sub(r"\[\d+\]", "", line)
            line = line.replace("_", "").replace("--", "\u2014")
            if line and not line.startswith("[Illustration"):
                paragraphs.append(line)
        paragraphs[0] = title_case(paragraphs[0])
        chapters.append(paragraphs)

    return chapters


def chapter_path(number: int, suffix: str) -> str:
    first = (number - 1) // 10 * 10 + 1
    return f"Chapters/{first}-{first + 9}/Chapter {number}{suffix}"


def git(folder: Path, *arguments: str) -> None:
    subprocess.run(
        ["git", "-c", "user.name=Candide", "-c", "user.email=c@example.com",
         *arguments],
        cwd=folder, check=True, stdout=subprocess.DEVNULL)


def make_text_vault(vault: Path, chapters: list[list[str]]) -> None:
    for number, paragraphs in enumerate(chapters, 1):
        body = "\n\n".join([f"Chapter {number}", *paragraphs])
        write(vault / chapter_path(number, ".txt"), body + "\n")
    for name, text in NOTES.items():
        write(vault / name, text)
    write(vault / ".gitignore", ".fernanda/\n")

    # Commit an earlier draft, then put the finished text back over it, so the
    # Git page lists edited, deleted, renamed, and new files
    edited = {number: vault / chapter_path(number, ".txt")
              for number in (1, 4, 17, 30)}
    finished = {path: path.read_text(encoding="utf-8")
                for path in edited.values()}

    draft = finished[edited[1]]
    for after, before in CHAPTER_1_DRAFT:
        if after not in draft:
            sys.exit(f"Chapter 1 doesn't have: {after}")
        draft = draft.replace(after, before, 1)
    write(edited[1], draft)
    for number in (4, 17, 30):
        blocks = finished[edited[number]].split("\n\n")
        write(edited[number], "\n\n".join(blocks[:4] + blocks[5:]))

    characters = vault / "Notes/Characters.txt"
    characters.rename(vault / "Notes/People.txt")

    git(vault, "init", "-q", "-b", "second-draft")
    git(vault, "add", "-A")
    git(vault, "commit", "-qm", "First draft")

    for path, text in finished.items():
        write(path, text)
    git(vault, "mv", "Notes/People.txt", "Notes/Characters.txt")
    (vault / "Drafts/Ending, first try.txt").unlink()
    write(vault / "Notes/El Dorado.txt",
          "Sheep: red, and faster than the best horses in Spain.\n")


def make_markdown_vault(vault: Path) -> None:
    for number in range(1, CHAPTER_COUNT + 1):
        write(vault / chapter_path(number, ".md"), f"# Chapter {number}\n")
    shutil.copy(HERE / "ThemesChapter.md", vault / chapter_path(1, ".md"))
    for name, text in NOTES.items():
        write(vault / name, text)

    git(vault, "init", "-q", "-b", "second-draft")
    git(vault, "add", "-A")
    git(vault, "commit", "-qm", "First draft")


def make_common_vault(vault: Path) -> None:
    for name, text in COMMON_NOTES.items():
        write(vault / name, text)
    shutil.copy(HERE / "FreytagsPyramid.pdf",
                vault / "Story structure/Freytag's Pyramid.pdf")


def main() -> None:
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    work = Path(sys.argv[1]).resolve()
    chapters = read_chapters(Path(sys.argv[2]))

    folders = [work / "Candide", work / "markdown", work / "Documents"]
    for folder in folders:
        if folder.exists():
            sys.exit(f"{folder} is already there. Start with an empty folder")

    make_text_vault(work / "Candide", chapters)
    make_markdown_vault(work / "markdown/Candide")
    make_common_vault(work / "Documents/Fernanda/Common Vault")


if __name__ == "__main__":
    main()
