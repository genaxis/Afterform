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
  OBSIDIAN_VAULT the Obsidian vault, the main home of the GDD (outside the project folder)

A script reaches this file after  sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))).
"""

import os

UTILITIES = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(UTILITIES)
PROJECT = os.path.join(ROOT, "Unreal Editor")
ASSETS = os.path.join(ROOT, "Assets")
ASSETS_SOURCE = os.path.join(ASSETS, "Source")
ASSETS_EXPORT = os.path.join(ASSETS, "Export")
DOCUMENTS = os.path.join(ROOT, "Documents")
GLOSSARY = os.path.join(DOCUMENTS, "Afterform_Glossary.xlsx")
# The Obsidian vault: the main home of the GDD since 2026-11-14 (Markdown notes, outside the project folder).
# The environment variable AFTERFORM_OBSIDIAN points elsewhere on another computer.
OBSIDIAN_VAULT = os.environ.get("AFTERFORM_OBSIDIAN", r"D:\Personal\Artem\Obsidian_Vaults\GDD_Afterform")


def document(language, kind, name):
    """Path of one document, for example document("Eng", "Word", "Afterform_GDD_Eng.docx")."""
    return os.path.join(DOCUMENTS, language, kind, name)
