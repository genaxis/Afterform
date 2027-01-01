"""Regression tests for document links, TXT export and minimal XLSX editing."""

import sys
import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest.mock import patch
import xml.etree.ElementTree as ET

sys.path.insert(0, str(Path(__file__).resolve().parent))
import AuditDocuments
from EditExcel import Workbook
from ExportBuildDocs import plain_text


class DocumentToolsTests(unittest.TestCase):
    """Exercise links without opening the editor or touching project books."""

    def makeBook(self, directory, prefix=""):
        """Create a tiny valid package with a formula and an unrelated part."""
        path = Path(directory) / "test.xlsx"
        namespace = "http://schemas.openxmlformats.org/spreadsheetml/2006/main"
        declaration = f'xmlns:{prefix[:-1]}="{namespace}"' if prefix else f'xmlns="{namespace}"'
        parts = {
            "[Content_Types].xml": '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/></Types>',
            "xl/workbook.xml": f'<workbook xmlns="{namespace}" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><sheets><sheet name="TEST" sheetId="1" r:id="rId1"/></sheets></workbook>',
            "xl/_rels/workbook.xml.rels": '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Target="worksheets/sheet1.xml" Type="worksheet"/></Relationships>',
            "xl/worksheets/sheet1.xml": f'<{prefix}worksheet {declaration}><{prefix}sheetData><{prefix}row r="1"><{prefix}c r="A1" t="inlineStr"><{prefix}is><{prefix}t>Label &amp; name</{prefix}t></{prefix}is></{prefix}c><{prefix}c r="B1"><{prefix}f>1+2</{prefix}f><{prefix}v>3</{prefix}v></{prefix}c></{prefix}row></{prefix}sheetData><{prefix}pageMargins left="1"/></{prefix}worksheet>',
            "xl/unrelated.bin": b"preserve-me\x00\xff",
        }
        with zipfile.ZipFile(path, "w") as archive:
            for name, data in parts.items():
                archive.writestr(name, data)
        return path

    def testHyperlinkPackage(self):
        """New hyperlink relationships survive saving; cell XML is unchanged."""
        for prefix in ("", "s:"):
            with self.subTest(prefix=prefix), tempfile.TemporaryDirectory() as directory:
                path = self.makeBook(directory, prefix)
                book = Workbook(path)
                oldCells = book.getCells("TEST")
                book.setHyperlink("TEST", "A1", "../../notes/file.md")
                book.save()
                saved = Workbook(path)
                self.assertEqual(oldCells, saved.getCells("TEST"))
                self.assertEqual(saved.files["xl/unrelated.bin"], b"preserve-me\x00\xff")
                self.assertIn("xl/worksheets/_rels/sheet1.xml.rels", saved.files)
                for name, value in saved.files.items():
                    if name.endswith((".xml", ".rels")):
                        ET.fromstring(value)
                xml = saved.files["xl/worksheets/sheet1.xml"].decode()
                self.assertLess(xml.index("hyperlinks"), xml.index("pageMargins"))

    def testHyperlinkReplaceAndIdempotence(self):
        """Replacing a destination does not duplicate links or relationships."""
        with tempfile.TemporaryDirectory() as directory:
            path = self.makeBook(directory)
            book = Workbook(path)
            book.setHyperlink("TEST", "A1", "https://example.test/?a=1&b=2")
            once = dict(book.files)
            book.setHyperlink("TEST", "A1", "https://example.test/?a=1&b=2")
            self.assertEqual(once, book.files)
            book.setHyperlink("TEST", "A1", "../changed.md")
            root = ET.fromstring(book.files["xl/worksheets/_rels/sheet1.xml.rels"])
            self.assertEqual(len(root), 1)
            self.assertEqual(root[0].get("Target"), "../changed.md")

    def testTextExport(self):
        """Both link formats export their labels rather than Markdown syntax."""
        text = '---\nchapter: 1\n---\n# Guide\n[[Note|Name]] [[Note\\|Table name]] [Co-op](Coop-Test.md#Some%20heading) `file.txt`\n'
        self.assertEqual(plain_text(text), "Guide\nName Table name Co-op file.txt\n")

    def testNormalizer(self):
        """A table link with a missing number resolves to the real heading."""
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source = root / "Source.md"
            target = root / "Target.md"
            source.write_text('| Link |\n|---|\n| [[Target#Заголовок|Текст]] |\n', encoding="utf-8")
            target.write_text('# 14.4 Заголовок\n', encoding="utf-8")
            notes = {source: source.read_text(encoding="utf-8"), target: target.read_text(encoding="utf-8")}
            with patch.object(AuditDocuments, "projectRoot", root), patch.object(AuditDocuments, "vaultRoot", root):
                AuditDocuments.normalizeLinks(notes)
                self.assertNotIn("[[", notes[source])
                self.assertIn("Target.md#14.4%20", notes[source])
                _, issues = AuditDocuments.checkNotes(notes)
                self.assertEqual(issues, [])
                self.assertEqual(AuditDocuments.normalizeLinks(notes), [])

    def testExportIgnoresLanguageFooter(self):
        """Vault language navigation is not printed in a packaged guide."""
        text = '# Guide\nRead [the guide](Other.md).\n\n[English](../Eng/Read-Me-Eng.md)\n'
        result = plain_text(text)
        self.assertIn("Read the guide.", result)
        self.assertNotIn("English", result)

    def testBrokenTableIsDetected(self):
        """Unescaped alias pipes must be reported as a column mismatch."""
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source = root / "Source.md"
            text = '| One | Two |\n|---|---|\n| Text | [[Source|Label]] |\n'
            source.write_text(text, encoding="utf-8")
            with patch.object(AuditDocuments, "projectRoot", root), patch.object(AuditDocuments, "vaultRoot", root):
                _, issues = AuditDocuments.checkNotes({source: text})
                self.assertTrue(any(issue["kind"] == "table-width" for issue in issues))

    def testAmbiguousTargetIsNotGuessed(self):
        """Two notes with the same name must not resolve arbitrarily."""
        root = Path(tempfile.gettempdir())
        source = root / "Source.md"
        notes = {source: "", root / "a/Target.md": "", root / "b/Target.md": ""}
        self.assertIsNone(AuditDocuments.resolveNote(source, "Target", notes))


if __name__ == "__main__":
    unittest.main()
