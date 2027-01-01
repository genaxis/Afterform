"""Export the player and co-op instructions for a packaged Afterform build."""

import argparse
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from ProjectPaths import OBSIDIAN_VAULT


BUILD_DOCUMENTS = {
    "Rus/Read-Me-Rus.md": "Afterform_ReadMe_Rus.txt",
    "Eng/Read-Me-Eng.md": "Afterform_ReadMe_Eng.txt",
    "Rus/Coop-Test-Rus.md": "Afterform_CoopTest_Rus.txt",
    "Eng/Coop-Test-Eng.md": "Afterform_CoopTest_Eng.txt",
}


def plain_text(note):
    """Export readable headings and labels from wiki or Markdown links."""
    text = re.sub(r"\A---\r?\n.*?\r?\n---\r?\n", "", note, count=1, flags=re.DOTALL)
    text = re.sub(r"^\[(?:English|Русский)\]\([^\n]+\)\s*$", "", text, flags=re.MULTILINE)
    text = re.sub(r"^#{1,6} +", "", text, flags=re.MULTILINE)
    text = re.sub(r"\[\[([^\]\n]+)\]\]",
                  lambda match: match[1].replace("\\|", "|").split("|", 1)[-1], text)
    text = re.sub(r"(?<!!)\[([^\]\n]+)\]\(([^\s)]+)\)", lambda match: match[1], text)
    return re.sub(r"`([^`\n]+)`", r"\1", text)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path, help="Windows folder of the packaged game")
    args = parser.parse_args()
    if not args.destination.is_dir():
        parser.error(f"destination must be an existing directory: {args.destination}")

    vault = Path(OBSIDIAN_VAULT)
    documents = {
        destination: plain_text((vault / source).read_text(encoding="utf-8-sig"))
        for source, destination in BUILD_DOCUMENTS.items()
    }
    for destination, text in documents.items():
        output = args.destination / destination
        output.write_text(text, encoding="utf-8-sig", newline="\r\n")
        print(output)


if __name__ == "__main__":
    main()
