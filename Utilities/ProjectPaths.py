"""
Folders of the project in one place. Every script takes its paths from here, so moving the project changes nothing
and no script holds a path of one computer.

  ROOT           the project folder (holds Assets, Backups, Builds, Documents, Temporary, Unreal Editor, Utilities)
  PROJECT        the Unreal project: Afterform.uproject, Source, Content, Config
  UTILITIES      this folder: helper scripts
  ASSETS_SOURCE  art that is edited in its own editor (MagicaVoxel, Qubicle, Aseprite)
  ASSETS_EXPORT  art that is ready for the game
  DOCUMENTS      documents: <language>/<kind>/<file>; languages Eng and Rus, kinds Word, Excel, Text, Markdown
  GLOSSARY       the one file of both languages: every name in English and Russian
  OBSIDIAN_VAULT the Obsidian vault, the main home of the GDD

A script reaches this file after  sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))).
"""

import os
from pathlib import Path

UTILITIES = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(UTILITIES)
PROJECT = os.path.join(ROOT, "Unreal Editor")
ASSETS = os.path.join(ROOT, "Assets")
ASSETS_SOURCE = os.path.join(ASSETS, "Source")
ASSETS_EXPORT = os.path.join(ASSETS, "Export")
DOCUMENTS = os.path.join(ROOT, "Documents")
GLOSSARY = os.path.join(DOCUMENTS, "Afterform_Glossary.xlsx")
# The Obsidian vault contains the current GDD and project rules.
# The environment variable AFTERFORM_OBSIDIAN points elsewhere on another computer.
OBSIDIAN_VAULT = os.environ.get("AFTERFORM_OBSIDIAN", os.path.join(DOCUMENTS, "Obsidian_Vaults", "Game_Afterform"))


def document(language, kind, name):
    """Path of one document, for example document("Eng", "Word", "Afterform_GDD_Eng.docx")."""
    return os.path.join(DOCUMENTS, language, kind, name)


def gdd_chapter(language, number):
    """Return the unique GDD note for a chapter number and language."""
    vault = Path(OBSIDIAN_VAULT)
    directory = vault / language / "GDD"
    if not directory.is_dir():
        directory = vault / "GDD" / language
    matches = sorted(directory.glob(f"{number:03d}[ -]*.md"))
    if not matches:
        matches = sorted(directory.glob(f"{number:02d} *.md"))
    if len(matches) != 1:
        raise ValueError(f"Expected one chapter {number:03d} in {directory}, found {len(matches)}")
    return str(matches[0])
