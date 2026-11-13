"""
Removes the old "EL" prefix from the project (owner, 2026-11-08):
  - C++: types, namespaces and files get the suffix _AF instead (AELHeroCharacter -> AHeroCharacter_AF,
    FELBossPhase -> FBossPhase_AF, ELRules -> Rules_AF, ELHUD.cpp -> HUD_AF.cpp); the reflected names are redirected in
    Config/DefaultEngine.ini, so existing assets keep loading;
  - asset names lose it (SM_ELOrdis -> SM_Ordis, DA_ELEnemyJudge -> DA_EnemyJudge, L_ELForge -> L_Forge): every text
    that names an asset is changed here, the assets themselves are renamed inside Unreal by Utilities/RenameAssetsEL.py.

  python -I Utilities/RenameEL.py --dry     lists what would change
  python -I Utilities/RenameEL.py           changes the files (run once; safe to run again: nothing is left to change)
"""

import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ProjectPaths  # noqa: E402
PROJECT = ProjectPaths.PROJECT
SOURCE = os.path.join(PROJECT, "Source")
# Words that only look like the prefix: content register codes (ELITEENEMY_...) and TELEGRAPHS.
KEEP = re.compile(r"^(ELITE|TELEGRAPH)")
TOKEN = re.compile(r"\b([AUFEIT]?)EL([A-Z]\w*)\b")
# Asset names: SM_ELOrdis, "MI_EL" + key, T_ELIcon_%s...
ASSET = re.compile(r"\b([A-Z]{1,4})_EL(?=[A-Z%{\"'\\])")
TEXT_FILES = (".h", ".cpp", ".inl", ".cs", ".ini", ".py", ".ps1", ".md", ".txt", ".json")


def defined_types():
    """Types and namespaces defined by the project (their prefix letter is kept, EL is dropped)."""
    found = set()
    for root, _, files in os.walk(SOURCE):
        for name in files:
            text = open(os.path.join(root, name), encoding="utf-8", errors="ignore").read()
            for match in re.finditer(r"\b(?:class|struct|enum class|enum|namespace)\s+(?:AFTERFORM_API\s+)?([AUFEIT]?EL[A-Z]\w*)", text):
                found.add(match.group(1))
            for match in re.finditer(r"IMPLEMENT_SIMPLE_AUTOMATION_TEST\((F\w+)", text):
                found.add(match.group(1))
            for match in re.finditer(r"DEFINE_LATENT_AUTOMATION_COMMAND\w*\((F\w+)", text):
                found.add(match.group(1))
            for match in re.finditer(r"DECLARE_\w*DELEGATE\w*\((F\w+)", text):
                found.add(match.group(1))
    return found


TYPES = defined_types()


def new_token(token):
    """AELFoo -> AFoo_AF when AELFoo is one of ours; ELFoo (namespace, file, reflected name) -> Foo_AF."""
    if KEEP.match(token):
        return token
    match = TOKEN.fullmatch(token)
    if not match:
        return token
    prefix, rest = match.groups()
    if prefix and token not in TYPES:
        # A prefix letter that belongs to the word itself ("ELx" with E as part of the name) never happens here,
        # but an unknown prefixed word is left alone to be safe.
        if "EL" + rest + prefix != token:
            return token
    return prefix + rest + "_AF"


def change_text(text):
    text = TOKEN.sub(lambda m: new_token(m.group(0)), text)
    return ASSET.sub(r"\1_", text)


def project_files():
    roots = [SOURCE, os.path.join(PROJECT, "Config"), ProjectPaths.UTILITIES, ProjectPaths.DOCUMENTS]
    for root in roots:
        for folder, dirs, files in os.walk(root):
            dirs[:] = [d for d in dirs if d not in ("__pycache__", "Intermediate")]
            for name in files:
                if name.endswith(TEXT_FILES) and name != "RenameEL.py":
                    yield os.path.join(folder, name)


def main():
    dry = "--dry" in sys.argv
    changed = 0
    samples = {}
    for path in project_files():
        text = open(path, encoding="utf-8-sig" if path.endswith((".txt",)) else "utf-8", errors="surrogateescape").read()
        new = change_text(text)
        if new != text:
            changed += 1
            for old in set(TOKEN.findall(text)):
                pass
            for match in set(m.group(0) for m in TOKEN.finditer(text)):
                if new_token(match) != match:
                    samples.setdefault(match, new_token(match))
            if not dry:
                bom = open(path, "rb").read(3) == b"\xef\xbb\xbf"
                with open(path, "w", encoding="utf-8-sig" if bom else "utf-8", errors="surrogateescape", newline="") as file:
                    file.write(new)
    # Source files named EL*.
    renames = []
    for folder, _, files in os.walk(SOURCE):
        for name in files:
            base, ext = os.path.splitext(name)
            if re.match(r"EL[A-Z]", base):
                renames.append((os.path.join(folder, name), os.path.join(folder, new_token(base) + ext)))
    targets = [new for _, new in renames]
    assert len(targets) == len(set(targets)), "two files would get one name"
    news = list(samples.values())
    clashes = sorted({n for n in news if news.count(n) > 1})
    print("files changed: %d, source files renamed: %d, names: %d, clashes: %s" % (changed, len(renames), len(samples), clashes[:10]))
    if dry:
        for old, new in sorted(samples.items())[:60]:
            print("  %s -> %s" % (old, new))
        return
    for old, new in renames:
        os.rename(old, new)
    # Redirects: every reflected name the assets may hold.
    lines = ["", "; Old names of the C++ types (the EL prefix became the _AF suffix on 2026-11-08); assets saved before keep loading."]
    for token in sorted(TYPES):
        prefix, rest = TOKEN.fullmatch(token).groups()
        old, new = "EL" + rest, rest + "_AF"
        kind = {"A": "ClassRedirects", "U": "ClassRedirects", "F": "StructRedirects", "E": "EnumRedirects"}.get(prefix)
        if kind:
            lines.append('+%s=(OldName="/Script/Afterform.%s",NewName="/Script/Afterform.%s")' % (kind, old, new))
    ini = os.path.join(PROJECT, "Config", "DefaultEngine.ini")
    text = open(ini, encoding="utf-8").read()
    if "[CoreRedirects]" not in text:
        text += "\n[CoreRedirects]\n"
    head, tail = text.split("[CoreRedirects]", 1)
    text = head + "[CoreRedirects]" + "\n".join(lines) + "\n" + tail.lstrip("\n")
    open(ini, "w", encoding="utf-8").write(text)
    print("done")


if __name__ == "__main__":
    main()
