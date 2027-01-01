"""
Writes the nodes of the Return Tree from Afterform_GameData_Eng, sheet RETURN TREE, into Source/Afterform/Private/Core/ReturnTreeNodes_AF.inl.
Run it after the sheet changes: python -I Utilities/MakeReturnTree.py
The sheet stays the one source of names, requirements and effects; which nodes already work is decided in code (ReturnTree_AF.cpp).
"""

import argparse
import os

import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ProjectPaths  # noqa: E402
ROOT = ProjectPaths.PROJECT
SHEET = ProjectPaths.document("Eng", "Excel", "Afterform_GameData_Eng.xlsx")
OUTPUT = os.path.join(ROOT, "Source", "Afterform", "Private", "Core", "ReturnTreeNodes_AF.inl")

# Values of the sheet's columns Branch and Level and the C++ names they become.
BRANCHES = {"Arsenal": "Arsenal", "Movement": "Movement", "Soul": "Soul", "Awakening": "Awakening"}
TIERS = {"1": "Tier1", "2": "Tier2", "3": "Tier3", "Soul I": "Soul1", "Soul II": "Soul2", "Awakening I": "Awakening1", "Awakening II": "Awakening2"}

# The pixel font has plain quotes and dashes only.
PLAIN = {"’": "'", "‘": "'", "“": '"', "”": '"', "–": "-", "—": "-", "…": "..."}


def plain(text):
    """Text the pixel font can draw, safe inside a C++ string."""
    text = str(text or "").strip()
    for old, new in PLAIN.items():
        text = text.replace(old, new)
    return text.replace("\\", "\\\\").replace('"', '\\"')


def activeRows():
    """Read active designs only; do not turn retired requirements into free nodes."""
    from EditExcel import Workbook
    book = Workbook(SHEET)
    cells = book.getCells('RETURN TREE')
    rows = []
    for ref, nodeId in cells.items():
        if not ref.startswith('C') or not ref[1:].isdigit() or not nodeId.startswith('RT_'):
            continue
        number = ref[1:]
        state = cells.get('I' + number, '')
        if state not in ('', 'Active'):
            continue
        row = tuple(cells.get(column + number, '') for column in 'ABCDEFGH')
        if row[4] == 'Essence':
            raise ValueError('Removed Essence node is still active: ' + nodeId)
        rows.append(row)
    activeIds = {row[2] for row in rows}
    for row in rows:
        for required in row[6].split('+'):
            required = required.strip()
            if required.startswith('RT_') and required not in activeIds:
                raise ValueError('Active node %s depends on inactive %s' % (row[2], required))
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='validate the data without writing runtime source')
    args = parser.parse_args()
    rows = activeRows()
    if args.check:
        print('Valid active Return Tree nodes:', len(rows))
        return
    lines = ["// Written by Utilities/MakeReturnTree.py from Afterform_GameData_Eng, sheet RETURN TREE. Do not edit by hand."]
    count = 0
    for row in rows:
        node_id = str(row[2] or "")
        if not node_id.startswith("RT_"):
            continue
        needs = [part.strip() for part in str(row[6] or "").split("+") if part.strip().startswith("RT_")]
        needs += ["", ""]
        hero = plain(row[1])
        hero_key = "Hero" + "".join(ch for ch in hero if ch.isalnum())
        lines.append('{ TEXT("%s"), TEXT("%s"), NSLOCTEXT("AfterformReturnTree", "%s", "%s"), ETreeBranch_AF::%s, ETreeTier_AF::%s, '
                     'NSLOCTEXT("AfterformReturnTree", "%s_Name", "%s"), NSLOCTEXT("AfterformReturnTree", "%s_Effect", "%s"), TEXT("%s"), TEXT("%s") },' % (
            node_id, hero, hero_key, hero, BRANCHES[str(row[4])], TIERS[str(row[5])], node_id, plain(row[3]), node_id, plain(row[7]), needs[0], needs[1]))
        count += 1
    with open(OUTPUT, "w", encoding="utf-8", newline="\r\n") as output:
        output.write("\n".join(lines) + "\n")
    print("Return Tree nodes:", count)


if __name__ == "__main__":
    main()
