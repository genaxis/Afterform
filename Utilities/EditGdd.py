"""
Small editor for the GDD Word files (.docx), pure Python, no extra libraries.

History since 2026-11-14: Word files are not updated any more (the owner's decision), the GDD lives in the Obsidian vault.
Kept because the older scripts of Utilities/GddUpdates import it.

Edits whole paragraphs found by their exact text and keeps the document's formatting: a replaced or inserted
paragraph takes the paragraph style (bullet, heading, normal) and the character style of the paragraph it is based on.
The XML is edited as text, so Word's namespaces and everything else in the file stay untouched.

Usage from another script:
    from EditGdd import GddDocument
    doc = GddDocument(path)
    doc.replace("Shift — dash / dodge;", "Shift (hold) — run;")
    doc.insert_after("Shift (hold) — run;", "N — walk mode on / off;")
    doc.save()
"""

import html
import os
import re
import shutil
import tempfile
import zipfile

PARAGRAPH = re.compile(r"<w:p(?: [^>]*)?>.*?</w:p>", re.DOTALL)
TEXT = re.compile(r"<w:t(?: [^>]*)?>(.*?)</w:t>", re.DOTALL)
PROPERTIES = re.compile(r"<w:pPr>.*?</w:pPr>", re.DOTALL)
RUN_PROPERTIES = re.compile(r"<w:r(?: [^>]*)?>\s*(<w:rPr>.*?</w:rPr>)", re.DOTALL)
OPEN_TAG = re.compile(r"<w:p(?: [^>]*)?>")
UNIQUE_IDS = re.compile(r' w14:(?:paraId|textId)="[^"]*"')


def paragraph_text(xml):
    """Visible text of one paragraph."""
    return html.unescape("".join(TEXT.findall(xml)))


class GddDocument:
    """One .docx opened for paragraph edits."""

    def __init__(self, path):
        self.path = path
        with zipfile.ZipFile(path) as archive:
            self.xml = archive.read("word/document.xml").decode("utf-8")
        self.changes = []

    def _find(self, text):
        """Returns the match of the paragraph whose text is exactly `text` (fails if missing or ambiguous)."""
        found = [m for m in PARAGRAPH.finditer(self.xml) if paragraph_text(m.group(0)).strip() == text.strip()]
        if len(found) != 1:
            raise ValueError("%s: expected one paragraph '%s', found %d" % (self.path, text, len(found)))
        return found[0]

    def find_containing(self, part):
        """The whole text of the one paragraph that contains `part`, or None."""
        found = [paragraph_text(m.group(0)).strip() for m in PARAGRAPH.finditer(self.xml) if part in paragraph_text(m.group(0))]
        return found[0] if len(found) == 1 else None

    def has(self, text):
        """True if a paragraph with exactly this text exists."""
        return any(paragraph_text(m.group(0)).strip() == text.strip() for m in PARAGRAPH.finditer(self.xml))

    @staticmethod
    def _build(template, text, keep_ids):
        """New paragraph with the template's paragraph and character style and the given text."""
        open_tag = OPEN_TAG.match(template).group(0)
        if not keep_ids:
            open_tag = UNIQUE_IDS.sub("", open_tag)
        properties = PROPERTIES.search(template)
        run_properties = RUN_PROPERTIES.search(template)
        return "%s%s<w:r>%s<w:t xml:space=\"preserve\">%s</w:t></w:r></w:p>" % (
            open_tag,
            properties.group(0) if properties else "",
            run_properties.group(1) if run_properties else "",
            html.escape(text, quote=False),
        )

    def replace(self, old_text, new_text):
        """Replaces the text of one paragraph. Does nothing if it already reads new_text."""
        if self.has(new_text) and not self.has(old_text):
            return
        match = self._find(old_text)
        self.xml = self.xml[:match.start()] + self._build(match.group(0), new_text, True) + self.xml[match.end():]
        self.changes.append("replaced: " + new_text)

    def insert_after(self, anchor_text, new_text, like_text=None):
        """Inserts a paragraph after the anchor, styled like `like_text` (default: like the anchor). Skips duplicates."""
        if self.has(new_text):
            return
        anchor = self._find(anchor_text)
        template = self._find(like_text).group(0) if like_text else anchor.group(0)
        self.xml = self.xml[:anchor.end()] + self._build(template, new_text, False) + self.xml[anchor.end():]
        self.changes.append("inserted: " + new_text)

    def replace_next(self, anchor_text, old_text, new_text):
        """Replaces the first paragraph reading old_text after the anchor (a table cell whose words repeat elsewhere)."""
        anchor = self._find(anchor_text)
        for match in PARAGRAPH.finditer(self.xml, anchor.end()):
            if paragraph_text(match.group(0)).strip() == old_text.strip():
                self.xml = self.xml[:match.start()] + self._build(match.group(0), new_text, True) + self.xml[match.end():]
                self.changes.append("replaced: " + new_text)
                return
            if paragraph_text(match.group(0)).strip() == new_text.strip():
                return

    def remove(self, text):
        """Removes the one paragraph whose text is exactly `text`."""
        match = self._find(text)
        self.xml = self.xml[:match.start()] + self.xml[match.end():]
        self.changes.append("removed: " + text)

    def save(self):
        """Writes the document back (other parts of the file are copied unchanged)."""
        if not self.changes:
            return []
        handle, temporary = tempfile.mkstemp(suffix=".docx")
        with zipfile.ZipFile(self.path) as source, zipfile.ZipFile(temporary, "w", zipfile.ZIP_DEFLATED) as target:
            for item in source.infolist():
                data = self.xml.encode("utf-8") if item.filename == "word/document.xml" else source.read(item.filename)
                target.writestr(item, data)
        os.close(handle)
        shutil.move(temporary, self.path)
        return self.changes
