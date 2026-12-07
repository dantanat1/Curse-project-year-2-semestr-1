"""Создаёт редактируемую версию первой части пояснительной записки."""

import re
from pathlib import Path

from docx import Document
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Cm, Pt, RGBColor


ROOT = Path(__file__).parent
SOURCE = ROOT / "Первая часть курсовой.md"
OUTPUT = ROOT / "Первая часть курсовой.docx"


def add_page_number(paragraph):
    field = OxmlElement("w:fldSimple")
    field.set(qn("w:instr"), "PAGE")
    paragraph._p.append(field)


def add_formatted_text(paragraph, source):
    """Поддерживает простые выделения **жирным** и *курсивом*."""
    parts = re.split(r"(\*\*[^*]+\*\*|\*[^*]+\*)", source)
    for part in parts:
        if not part:
            continue
        run = paragraph.add_run(part.strip("*") if part.startswith("*") else part)
        run.bold = part.startswith("**")
        run.italic = part.startswith("*") and not part.startswith("**")


document = Document()
section = document.sections[0]
section.page_width = Cm(21)
section.page_height = Cm(29.7)
section.left_margin = Cm(3)
section.right_margin = Cm(1)
section.top_margin = Cm(2)
section.bottom_margin = Cm(2)

normal = document.styles["Normal"]
normal.font.name = "Times New Roman"
normal.font.size = Pt(14)
normal.paragraph_format.line_spacing = 1.5
normal.paragraph_format.first_line_indent = Cm(1.25)
normal.paragraph_format.space_after = Pt(0)
normal.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.JUSTIFY

for style_name in ("Title", "Heading 1", "Heading 2", "Heading 3"):
    style = document.styles[style_name]
    style.font.name = "Times New Roman"
    style.font.size = Pt(14 if style_name != "Title" else 16)
    style.font.bold = True
    style.font.color.rgb = RGBColor(0, 0, 0)
    style.paragraph_format.space_before = Pt(14)
    style.paragraph_format.space_after = Pt(10)
    style.paragraph_format.keep_with_next = True

footer = section.footer.paragraphs[0]
footer.alignment = WD_ALIGN_PARAGRAPH.CENTER
add_page_number(footer)

for raw in SOURCE.read_text(encoding="utf-8").splitlines():
    line = raw.strip()
    if not line:
        continue
    if line.startswith("# "):
        heading = line[2:]
        if heading.startswith("1 ") or heading.startswith("СПИСОК"):
            document.add_page_break()
        paragraph = document.add_paragraph(style="Title" if heading.startswith("Интерактивная") else "Heading 1")
        paragraph.alignment = WD_ALIGN_PARAGRAPH.CENTER if heading.startswith("Интерактивная") else WD_ALIGN_PARAGRAPH.LEFT
        add_formatted_text(paragraph, heading)
    elif line.startswith("## "):
        paragraph = document.add_paragraph(style="Heading 2")
        add_formatted_text(paragraph, line[3:])
    elif line.startswith("### "):
        paragraph = document.add_paragraph(style="Heading 3")
        add_formatted_text(paragraph, line[4:])
    else:
        match = re.match(r"^\d+\.\s+", line)
        paragraph = document.add_paragraph()
        if match:
            paragraph.paragraph_format.left_indent = Cm(1.25)
            paragraph.paragraph_format.first_line_indent = Cm(-0.75)
        add_formatted_text(paragraph, line)

document.core_properties.title = "Интерактивная система трассировки лучей — первая часть курсовой"
document.save(OUTPUT)
print(OUTPUT)
