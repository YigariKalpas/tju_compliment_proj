#!/usr/bin/env python3
"""Local A-defense material builder: Markdown -> DOCX (OOXML) + standalone HTML preview.

No Word/LibreOffice/pandoc is required. DOCX is written as a minimal valid OOXML package
with ZipArchive-compatible zipfile, and the HTML preview inlines images as base64.
"""
from __future__ import annotations

import base64
import datetime as _dt
import html
import re
import struct
import sys
import zipfile
from pathlib import Path
from xml.sax.saxutils import escape as xml_escape

ROOT = Path(__file__).resolve().parents[1]
MD_PATH = ROOT / "A模块_设计与实现文档.md"
DOCX_PATH = ROOT / "A模块_设计与实现文档.docx"
HTML_PATH = ROOT / "A模块_设计与实现文档.html"

W_NS = "http://schemas.openxmlformats.org/wordprocessingml/2006/main"
R_NS = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
REL_NS = "http://schemas.openxmlformats.org/package/2006/relationships"
CT_NS = "http://schemas.openxmlformats.org/package/2006/content-types"


def png_size(path: Path) -> tuple[int, int]:
    with path.open("rb") as f:
        header = f.read(24)
    if header[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(f"not a PNG: {path}")
    return struct.unpack(">II", header[16:24])


def parse_inline(text: str) -> list[tuple[str, bool, bool]]:
    """Return [(text, bold, code)] for **bold** and `code`."""
    out: list[tuple[str, bool, bool]] = []
    pattern = re.compile(r"(\*\*.*?\*\*|`[^`]*`)")
    pos = 0
    for m in pattern.finditer(text):
        if m.start() > pos:
            out.append((text[pos:m.start()], False, False))
        token = m.group(0)
        if token.startswith("**") and token.endswith("**"):
            out.append((token[2:-2], True, False))
        else:
            out.append((token[1:-1], False, True))
        pos = m.end()
    if pos < len(text):
        out.append((text[pos:], False, False))
    return out or [("", False, False)]


def parse_markdown(md: str) -> list[dict]:
    lines = md.splitlines()
    blocks: list[dict] = []
    i = 0
    paragraph: list[str] = []

    def flush_paragraph() -> None:
        nonlocal paragraph
        if paragraph:
            blocks.append({"type": "p", "text": " ".join(x.strip() for x in paragraph)})
            paragraph = []

    while i < len(lines):
        line = lines[i]
        if line.startswith("```"):
            flush_paragraph()
            i += 1
            code: list[str] = []
            while i < len(lines) and not lines[i].startswith("```"):
                code.append(lines[i])
                i += 1
            if i < len(lines):
                i += 1
            blocks.append({"type": "code", "text": "\n".join(code)})
            continue

        if not line.strip():
            flush_paragraph()
            i += 1
            continue

        m = re.match(r"^(#{1,3})\s+(.*)$", line)
        if m:
            flush_paragraph()
            blocks.append({"type": "h", "level": len(m.group(1)), "text": m.group(2).strip()})
            i += 1
            continue

        m = re.match(r"^!\[(.*?)\]\((.*?)\)\s*$", line.strip())
        if m:
            flush_paragraph()
            blocks.append({"type": "img", "alt": m.group(1), "src": m.group(2)})
            i += 1
            continue

        if line.lstrip().startswith("|") and i + 1 < len(lines) and re.match(r"^\s*\|?\s*:?-{2,}", lines[i + 1]):
            flush_paragraph()
            rows: list[list[str]] = []
            while i < len(lines) and lines[i].lstrip().startswith("|"):
                raw = lines[i].strip().strip("|")
                cells = [c.strip() for c in raw.split("|")]
                if not re.match(r"^:?-{2,}:?$", cells[0].strip() if cells else ""):
                    rows.append(cells)
                i += 1
            blocks.append({"type": "table", "rows": rows})
            continue

        if line.startswith(">"):
            flush_paragraph()
            quote: list[str] = []
            while i < len(lines) and lines[i].startswith(">"):
                quote.append(lines[i].lstrip(">").strip())
                i += 1
            blocks.append({"type": "quote", "text": " ".join(q for q in quote if q)})
            continue

        if re.match(r"^-\s+", line):
            flush_paragraph()
            items: list[str] = []
            while i < len(lines) and re.match(r"^-\s+", lines[i]):
                items.append(re.sub(r"^-\s+", "", lines[i]).strip())
                i += 1
            blocks.append({"type": "list", "items": items})
            continue

        if line.strip() == "---":
            flush_paragraph()
            i += 1
            continue

        paragraph.append(line)
        i += 1

    flush_paragraph()
    return blocks


# ----------------------------- HTML preview -----------------------------

HTML_CSS = """
:root { color-scheme: light; }
body { max-width: 900px; margin: 32px auto; padding: 0 28px 56px;
       font-family: "Microsoft YaHei", "PingFang SC", "Noto Sans CJK SC", sans-serif;
       color: #1f2937; line-height: 1.75; background: #fff; }
h1 { color: #1e3a8a; font-size: 28px; border-bottom: 3px solid #315be8; padding-bottom: 10px; }
h2 { color: #1e3a8a; font-size: 22px; margin-top: 34px; border-left: 5px solid #315be8; padding-left: 10px; }
h3 { color: #1e40af; font-size: 18px; margin-top: 26px; }
blockquote { margin: 14px 0; padding: 10px 16px; border-left: 4px solid #93a7d9;
             background: #f5f8ff; color: #374151; }
code { font-family: Consolas, "Cascadia Mono", monospace; background: #eef2f7;
       padding: 1px 5px; border-radius: 3px; font-size: 0.92em; }
pre { background: #f6f8fb; border: 1px solid #d8e0ee; border-radius: 6px;
      padding: 12px 14px; overflow-x: auto; line-height: 1.5; }
pre code { background: transparent; padding: 0; font-size: 13px; }
table { border-collapse: collapse; width: 100%; margin: 14px 0 20px; font-size: 14px; }
th, td { border: 1px solid #cbd5e1; padding: 7px 9px; vertical-align: top; }
th { background: #e8efff; color: #1e3a8a; text-align: left; }
tr:nth-child(even) td { background: #fafcff; }
img { display: block; max-width: 100%; margin: 14px auto 4px; border: 1px solid #dbe3f0;
      border-radius: 6px; }
.img-caption { text-align: center; color: #4b5563; font-size: 13px; margin: 4px 0 18px; }
ul { padding-left: 24px; }
@media print {
  body { max-width: none; margin: 0; padding: 0; font-size: 10.5pt; }
  h2 { page-break-after: avoid; } h3 { page-break-after: avoid; }
  pre, table, img { page-break-inside: avoid; }
  a { color: inherit; text-decoration: none; }
}
"""


def inline_html(text: str) -> str:
    parts = []
    for seg, bold, code in parse_inline(text):
        s = html.escape(seg)
        if code:
            s = f"<code>{s}</code>"
        if bold:
            s = f"<strong>{s}</strong>"
        parts.append(s)
    return "".join(parts)


def render_html(blocks: list[dict]) -> str:
    body: list[str] = []
    for b in blocks:
        t = b["type"]
        if t == "h":
            level = min(3, b["level"])
            body.append(f"<h{level}>{inline_html(b['text'])}</h{level}>")
        elif t == "p":
            body.append(f"<p>{inline_html(b['text'])}</p>")
        elif t == "quote":
            body.append(f"<blockquote>{inline_html(b['text'])}</blockquote>")
        elif t == "list":
            items = "".join(f"<li>{inline_html(x)}</li>" for x in b["items"])
            body.append(f"<ul>{items}</ul>")
        elif t == "code":
            body.append(f"<pre><code>{html.escape(b['text'])}</code></pre>")
        elif t == "table":
            rows = b["rows"]
            if not rows:
                continue
            head = "".join(f"<th>{inline_html(c)}</th>" for c in rows[0])
            rest = "".join(
                "<tr>" + "".join(f"<td>{inline_html(c)}</td>" for c in row) + "</tr>"
                for row in rows[1:]
            )
            body.append(f"<table><thead><tr>{head}</tr></thead><tbody>{rest}</tbody></table>")
        elif t == "img":
            path = (MD_PATH.parent / b["src"]).resolve()
            mime = "image/png" if path.suffix.lower() == ".png" else "image/jpeg"
            data = base64.b64encode(path.read_bytes()).decode("ascii")
            alt = html.escape(b["alt"])
            body.append(f'<figure><img src="data:{mime};base64,{data}" alt="{alt}">')
            body.append(f'<figcaption class="img-caption">{alt}</figcaption></figure>')
    return (
        "<!doctype html><html lang=\"zh-CN\"><head><meta charset=\"utf-8\">"
        "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">"
        "<title>mini-C A 模块文档</title>"
        f"<style>{HTML_CSS}</style></head><body>\n" + "\n".join(body) + "\n</body></html>\n"
    )


# ----------------------------- DOCX builder -----------------------------

def rpr_xml(bold: bool = False, code: bool = False, size: int | None = None, color: str | None = None) -> str:
    pieces = []
    if code:
        pieces.append('<w:rFonts w:ascii="Consolas" w:hAnsi="Consolas" w:cs="Consolas"/>')
    if bold:
        pieces.append("<w:b/><w:bCs/>")
    if color:
        pieces.append(f'<w:color w:val="{color}"/>')
    if size:
        pieces.append(f'<w:sz w:val="{size}"/><w:szCs w:val="{size}"/>')
    return f"<w:rPr>{''.join(pieces)}</w:rPr>" if pieces else ""


def run_xml(text: str, bold: bool = False, code: bool = False, size: int | None = None,
            color: str | None = None) -> str:
    rpr = rpr_xml(bold, code, size, color)
    # Preserve spaces and line breaks inside a paragraph unless code block (handled separately).
    if "\n" in text:
        chunks = text.split("\n")
        inner = "<w:br/>".join(
            f'<w:t xml:space="preserve">{xml_escape(c)}</w:t>' for c in chunks
        )
    else:
        inner = f'<w:t xml:space="preserve">{xml_escape(text)}</w:t>'
    return f"<w:r>{rpr}{inner}</w:r>"


def paragraph_xml(text: str, style: str | None = None, extra_ppr: str = "") -> str:
    ppr_parts = []
    if style:
        ppr_parts.append(f'<w:pStyle w:val="{style}"/>')
    if extra_ppr:
        ppr_parts.append(extra_ppr)
    ppr = f"<w:pPr>{''.join(ppr_parts)}</w:pPr>" if ppr_parts else ""
    runs = "".join(
        run_xml(seg, bold=bold, code=code, size=18 if code else None)
        for seg, bold, code in parse_inline(text)
    )
    return f"<w:p>{ppr}{runs}</w:p>"


def simple_ppr(style: str | None = None, **attrs: str) -> str:
    parts = []
    if style:
        parts.append(f'<w:pStyle w:val="{style}"/>')
    return "".join(parts)


def table_xml(rows: list[list[str]]) -> str:
    if not rows:
        return ""
    ncols = max(len(r) for r in rows)
    rows = [r + [""] * (ncols - len(r)) for r in rows]

    # Column widths (twips): content-width proportional, clamped.
    total_twips = 9000
    weights = []
    for c in range(ncols):
        longest = max(len(re.sub(r"[`*]", "", r[c])) for r in rows)
        weights.append(max(6, min(longest, 28)))
    s = sum(weights)
    widths = [max(700, int(total_twips * w / s)) for w in weights]
    # normalize sum to total
    diff = total_twips - sum(widths)
    widths[-1] += diff if diff > -700 else 0
    if diff < -700:
        widths = [int(w * total_twips / sum(widths)) for w in widths]

    border = (
        '<w:tblBorders>'
        '<w:top w:val="single" w:sz="4" w:space="0" w:color="B7C4DE"/>'
        '<w:left w:val="single" w:sz="4" w:space="0" w:color="B7C4DE"/>'
        '<w:bottom w:val="single" w:sz="4" w:space="0" w:color="B7C4DE"/>'
        '<w:right w:val="single" w:sz="4" w:space="0" w:color="B7C4DE"/>'
        '<w:insideH w:val="single" w:sz="4" w:space="0" w:color="D4DCEB"/>'
        '<w:insideV w:val="single" w:sz="4" w:space="0" w:color="D4DCEB"/>'
        '</w:tblBorders>'
    )
    grid = "".join(f'<w:gridCol w:w="{w}"/>' for w in widths)
    out = [
        '<w:tbl><w:tblPr>'
        '<w:tblW w:w="0" w:type="auto"/>'
        '<w:jc w:val="center"/>'
        f'{border}'
        '<w:tblLayout w:type="fixed"/>'
        '<w:tblCellMar><w:top w:w="60" w:type="dxa"/><w:left w:w="80" w:type="dxa"/>'
        '<w:bottom w:w="60" w:type="dxa"/><w:right w:w="80" w:type="dxa"/></w:tblCellMar>'
        '<w:tblLook w:val="04A0" w:firstRow="1" w:lastRow="0" w:firstColumn="1" '
        'w:lastColumn="0" w:noHBand="0" w:noVBand="1"/>'
        f'</w:tblPr><w:tblGrid>{grid}</w:tblGrid>'
    ]
    for ri, row in enumerate(rows):
        header = ri == 0
        trp = '<w:trPr><w:tblHeader/></w:trPr>' if header else ''
        cells = []
        for ci, cell in enumerate(row):
            shade = '<w:shd w:val="clear" w:color="auto" w:fill="E8EFFF"/>' if header else ''
            runs = []
            parts = parse_inline(cell)
            for seg, bold, code in parts:
                runs.append(run_xml(seg, bold=bold or header, code=code,
                                    size=17 if code else 18, color="1E3A8A" if header else None))
            if not runs:
                runs.append(run_xml("", bold=header))
            cells.append(
                f'<w:tc><w:tcPr><w:tcW w:w="{widths[ci]}" w:type="dxa"/>{shade}'
                '<w:vAlign w:val="top"/></w:tcPr>'
                f'<w:p><w:pPr><w:pStyle w:val="TableText"/></w:pPr>{"".join(runs)}</w:p></w:tc>'
            )
        out.append(f'<w:tr>{trp}{"".join(cells)}</w:tr>')
    out.append('</w:tbl>')
    # Spacing paragraph after table
    out.append('<w:p><w:pPr><w:spacing w:after="80"/></w:pPr></w:p>')
    return "".join(out)


def image_xml(run_id: int, rel_id: str, path: Path, alt: str) -> str:
    w, h = png_size(path)
    max_w_emu = int(6.2 * 914400)
    max_h_emu = int(7.2 * 914400)
    cx = max_w_emu
    cy = int(cx * h / w)
    if cy > max_h_emu:
        cy = max_h_emu
        cx = int(cy * w / h)
    name = f"Picture {run_id}"
    did = run_id
    return (
        '<w:p><w:pPr><w:jc w:val="center"/><w:spacing w:before="120" w:after="40"/></w:pPr>'
        '<w:r><w:drawing>'
        f'<wp:inline distT="0" distB="0" distL="0" distR="0" '
        'xmlns:wp="http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing">'
        f'<wp:extent cx="{cx}" cy="{cy}"/>'
        f'<wp:docPr id="{did}" name="{xml_escape(name)}" descr="{xml_escape(alt)}"/>'
        '<wp:cNvGraphicFramePr><a:graphicFrameLocks '
        'xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" noChangeAspect="1"/>'
        '</wp:cNvGraphicFramePr>'
        '<a:graphic xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main">'
        '<a:graphicData uri="http://schemas.openxmlformats.org/drawingml/2006/picture">'
        '<pic:pic xmlns:pic="http://schemas.openxmlformats.org/drawingml/2006/picture">'
        f'<pic:nvPicPr><pic:cNvPr id="{did}" name="{xml_escape(name)}"/><pic:cNvPicPr/></pic:nvPicPr>'
        f'<pic:blipFill><a:blip r:embed="{rel_id}"/><a:stretch><a:fillRect/></a:stretch></pic:blipFill>'
        f'<pic:spPr><a:xfrm><a:off x="0" y="0"/><a:ext cx="{cx}" cy="{cy}"/></a:xfrm>'
        '<a:prstGeom prst="rect"><a:avLst/></a:prstGeom></pic:spPr>'
        '</pic:pic></a:graphicData></a:graphic></wp:inline></w:drawing></w:r></w:p>'
    )


def build_docx(blocks: list[dict]) -> None:
    body: list[str] = []
    rels: list[tuple[str, str, str]] = []  # (rId, type, target)
    media: dict[str, bytes] = {}
    image_no = 0

    # Base relationships
    rels.append(("rId1", "http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles", "styles.xml"))
    rels.append(("rId2", "http://schemas.openxmlformats.org/officeDocument/2006/relationships/settings", "settings.xml"))
    next_rid = 3

    for b in blocks:
        t = b["type"]
        if t == "h":
            lvl = min(3, b["level"])
            style = f"Heading{lvl}"
            body.append(paragraph_xml(b["text"], style=style))
        elif t == "p":
            body.append(paragraph_xml(b["text"]))
        elif t == "quote":
            body.append(paragraph_xml(b["text"], style="Quote"))
        elif t == "list":
            for item in b["items"]:
                ppr = ('<w:ind w:left="420" w:hanging="260"/>'
                       '<w:spacing w:after="60" w:line="280" w:lineRule="auto"/>')
                runs = (f'<w:r>{rpr_xml(color="315BE8")}<w:t xml:space="preserve">• </w:t></w:r>'
                        + "".join(run_xml(seg, bold=bold, code=code, size=18 if code else None)
                                  for seg, bold, code in parse_inline(item)))
                body.append(f"<w:p><w:pPr>{ppr}</w:pPr>{runs}</w:p>")
        elif t == "code":
            lines = b["text"].split("\n")
            runs = []
            for idx, line in enumerate(lines):
                if idx:
                    runs.append("<w:r><w:br/></w:r>")
                runs.append(run_xml(line, code=True, size=17))
            ppr = ('<w:pStyle w:val="CodeBlock"/>'
                   '<w:shd w:val="clear" w:color="auto" w:fill="F5F7FA"/>')
            body.append(f"<w:p><w:pPr>{ppr}</w:pPr>{''.join(runs)}</w:p>")
        elif t == "table":
            body.append(table_xml(b["rows"]))
        elif t == "img":
            path = (MD_PATH.parent / b["src"]).resolve()
            image_no += 1
            rid = f"rId{next_rid}"
            next_rid += 1
            ext = path.suffix.lower()
            media_name = f"image{image_no}{ext}"
            media[media_name] = path.read_bytes()
            rels.append((rid, "http://schemas.openxmlformats.org/officeDocument/2006/relationships/image",
                         f"media/{media_name}"))
            body.append(image_xml(image_no, rid, path, b["alt"]))
            body.append(paragraph_xml(b["alt"], style="Caption"))

    sect = (
        '<w:sectPr>'
        '<w:pgSz w:w="11906" w:h="16838"/>'
        '<w:pgMar w:top="1134" w:right="1134" w:bottom="1134" w:left="1134" '
        'w:header="567" w:footer="567" w:gutter="0"/>'
        '<w:cols w:space="720"/>'
        '<w:docGrid w:linePitch="312"/>'
        '</w:sectPr>'
    )
    document = (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        f'<w:document xmlns:w="{W_NS}" xmlns:r="{R_NS}" '
        'xmlns:wp="http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing" '
        'xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" '
        'xmlns:pic="http://schemas.openxmlformats.org/drawingml/2006/picture">'
        f'<w:body>{"".join(body)}{sect}</w:body></w:document>'
    )

    styles = f'''<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<w:styles xmlns:w="{W_NS}">
  <w:docDefaults>
    <w:rPrDefault><w:rPr><w:rFonts w:ascii="Calibri" w:hAnsi="Calibri" w:eastAsia="Microsoft YaHei" w:cs="Calibri"/><w:sz w:val="21"/><w:szCs w:val="21"/></w:rPr></w:rPrDefault>
    <w:pPrDefault><w:pPr><w:spacing w:after="100" w:line="300" w:lineRule="auto"/></w:pPr></w:pPrDefault>
  </w:docDefaults>
  <w:style w:type="paragraph" w:default="1" w:styleId="Normal"><w:name w:val="Normal"/><w:qFormat/><w:pPr><w:spacing w:after="100" w:line="300" w:lineRule="auto"/></w:pPr><w:rPr><w:rFonts w:ascii="Calibri" w:hAnsi="Calibri" w:eastAsia="Microsoft YaHei"/><w:sz w:val="21"/><w:szCs w:val="21"/></w:rPr></w:style>
  <w:style w:type="paragraph" w:styleId="Title"><w:name w:val="Title"/><w:basedOn w:val="Normal"/><w:qFormat/><w:pPr><w:spacing w:before="0" w:after="220"/><w:jc w:val="center"/></w:pPr><w:rPr><w:rFonts w:ascii="Calibri" w:hAnsi="Calibri" w:eastAsia="Microsoft YaHei"/><w:b/><w:color w:val="1E3A8A"/><w:sz w:val="40"/><w:szCs w:val="40"/></w:rPr></w:style>
  <w:style w:type="paragraph" w:styleId="Heading1"><w:name w:val="heading 1"/><w:basedOn w:val="Normal"/><w:next w:val="Normal"/><w:qFormat/><w:pPr><w:keepNext/><w:spacing w:before="300" w:after="140"/><w:outlineLvl w:val="0"/></w:pPr><w:rPr><w:rFonts w:ascii="Calibri" w:hAnsi="Calibri" w:eastAsia="Microsoft YaHei"/><w:b/><w:color w:val="1E3A8A"/><w:sz w:val="32"/><w:szCs w:val="32"/></w:rPr></w:style>
  <w:style w:type="paragraph" w:styleId="Heading2"><w:name w:val="heading 2"/><w:basedOn w:val="Normal"/><w:next w:val="Normal"/><w:qFormat/><w:pPr><w:keepNext/><w:spacing w:before="260" w:after="120"/><w:outlineLvl w:val="1"/></w:pPr><w:rPr><w:rFonts w:ascii="Calibri" w:hAnsi="Calibri" w:eastAsia="Microsoft YaHei"/><w:b/><w:color w:val="1E40AF"/><w:sz w:val="28"/><w:szCs w:val="28"/></w:rPr></w:style>
  <w:style w:type="paragraph" w:styleId="Heading3"><w:name w:val="heading 3"/><w:basedOn w:val="Normal"/><w:next w:val="Normal"/><w:qFormat/><w:pPr><w:keepNext/><w:spacing w:before="200" w:after="100"/><w:outlineLvl w:val="2"/></w:pPr><w:rPr><w:rFonts w:ascii="Calibri" w:hAnsi="Calibri" w:eastAsia="Microsoft YaHei"/><w:b/><w:color w:val="1E40AF"/><w:sz w:val="24"/><w:szCs w:val="24"/></w:rPr></w:style>
  <w:style w:type="paragraph" w:styleId="Quote"><w:name w:val="Quote"/><w:basedOn w:val="Normal"/><w:pPr><w:ind w:left="360" w:right="240"/><w:spacing w:before="80" w:after="120"/><w:shd w:val="clear" w:color="auto" w:fill="F5F8FF"/></w:pPr><w:rPr><w:color w:val="374151"/><w:sz w:val="20"/><w:szCs w:val="20"/></w:rPr></w:style>
  <w:style w:type="paragraph" w:styleId="Caption"><w:name w:val="Caption"/><w:basedOn w:val="Normal"/><w:pPr><w:spacing w:before="0" w:after="120"/><w:jc w:val="center"/></w:pPr><w:rPr><w:color w:val="4B5563"/><w:sz w:val="19"/><w:szCs w:val="19"/></w:rPr></w:style>
  <w:style w:type="paragraph" w:styleId="TableText"><w:name w:val="Table Text"/><w:basedOn w:val="Normal"/><w:pPr><w:spacing w:before="20" w:after="20" w:line="240" w:lineRule="auto"/></w:pPr><w:rPr><w:sz w:val="19"/><w:szCs w:val="19"/></w:rPr></w:style>
  <w:style w:type="paragraph" w:styleId="CodeBlock"><w:name w:val="Code Block"/><w:basedOn w:val="Normal"/><w:pPr><w:spacing w:before="40" w:after="120" w:line="240" w:lineRule="auto"/><w:ind w:left="120" w:right="120"/><w:shd w:val="clear" w:color="auto" w:fill="F5F7FA"/></w:pPr><w:rPr><w:rFonts w:ascii="Consolas" w:hAnsi="Consolas" w:cs="Consolas"/><w:sz w:val="17"/><w:szCs w:val="17"/></w:rPr></w:style>
</w:styles>
'''
    settings = f'''<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<w:settings xmlns:w="{W_NS}">
  <w:zoom w:percent="100"/>
  <w:defaultTabStop w:val="420"/>
  <w:characterSpacingControl w:val="doNotCompress"/>
  <w:compat/>
</w:settings>
'''
    doc_rels = (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        f'<Relationships xmlns="{REL_NS}">'
        + "".join(
            f'<Relationship Id="{rid}" Type="{typ}" Target="{target}"/>'
            for rid, typ, target in rels
        )
        + '</Relationships>'
    )
    pkg_rels = (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        f'<Relationships xmlns="{REL_NS}">'
        '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>'
        '<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties" Target="docProps/core.xml"/>'
        '<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/extended-properties" Target="docProps/app.xml"/>'
        '</Relationships>'
    )
    content_types = (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        f'<Types xmlns="{CT_NS}">'
        '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
        '<Default Extension="xml" ContentType="application/xml"/>'
        '<Default Extension="png" ContentType="image/png"/>'
        '<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>'
        '<Override PartName="/word/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"/>'
        '<Override PartName="/word/settings.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.settings+xml"/>'
        '<Override PartName="/docProps/core.xml" ContentType="application/vnd.openxmlformats-package.core-properties+xml"/>'
        '<Override PartName="/docProps/app.xml" ContentType="application/vnd.openxmlformats-officedocument.extended-properties+xml"/>'
        '</Types>'
    )
    now = _dt.datetime.now(_dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    core = (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        '<cp:coreProperties xmlns:cp="http://schemas.openxmlformats.org/package/2006/metadata/core-properties" '
        'xmlns:dc="http://purl.org/dc/elements/1.1/" xmlns:dcterms="http://purl.org/dc/terms/" '
        'xmlns:dcmitype="http://purl.org/dc/dcmitype/" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance">'
        '<dc:title>mini-C 编译器 A 模块文档</dc:title><dc:creator>YigariKalpas</dc:creator>'
        '<cp:lastModifiedBy>YigariKalpas</cp:lastModifiedBy>'
        f'<dcterms:created xsi:type="dcterms:W3CDTF">{now}</dcterms:created>'
        f'<dcterms:modified xsi:type="dcterms:W3CDTF">{now}</dcterms:modified>'
        '</cp:coreProperties>'
    )
    app = (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        '<Properties xmlns="http://schemas.openxmlformats.org/officeDocument/2006/extended-properties" '
        'xmlns:vt="http://schemas.openxmlformats.org/officeDocument/2006/docPropsVTypes">'
        '<Application>Local OOXML Builder</Application><DocSecurity>0</DocSecurity>'
        '<ScaleCrop>false</ScaleCrop><Company></Company><LinksUpToDate>false</LinksUpToDate>'
        '<SharedDoc>false</SharedDoc><HyperlinksChanged>false</HyperlinksChanged><AppVersion>1.0</AppVersion>'
        '</Properties>'
    )

    with zipfile.ZipFile(DOCX_PATH, "w", zipfile.ZIP_DEFLATED) as zf:
        zf.writestr("[Content_Types].xml", content_types.encode("utf-8"))
        zf.writestr("_rels/.rels", pkg_rels.encode("utf-8"))
        zf.writestr("docProps/core.xml", core.encode("utf-8"))
        zf.writestr("docProps/app.xml", app.encode("utf-8"))
        zf.writestr("word/document.xml", document.encode("utf-8"))
        zf.writestr("word/styles.xml", styles.encode("utf-8"))
        zf.writestr("word/settings.xml", settings.encode("utf-8"))
        zf.writestr("word/_rels/document.xml.rels", doc_rels.encode("utf-8"))
        for name, data in media.items():
            zf.writestr(f"word/media/{name}", data)


def validate_docx() -> None:
    import xml.etree.ElementTree as ET
    with zipfile.ZipFile(DOCX_PATH) as zf:
        bad = zf.testzip()
        if bad:
            raise RuntimeError(f"corrupt zip entry: {bad}")
        names = set(zf.namelist())
        for required in [
            "[Content_Types].xml", "_rels/.rels", "word/document.xml",
            "word/styles.xml", "word/settings.xml", "word/_rels/document.xml.rels",
            "docProps/core.xml", "docProps/app.xml",
        ]:
            if required not in names:
                raise RuntimeError(f"missing part: {required}")
        for name in names:
            if name.endswith(".xml") or name.endswith(".rels"):
                ET.fromstring(zf.read(name))
        rels = ET.fromstring(zf.read("word/_rels/document.xml.rels"))
        for rel in rels:
            target = rel.attrib["Target"]
            if target.startswith("media/"):
                if f"word/{target}" not in names:
                    raise RuntimeError(f"missing media target: {target}")
    print(f"DOCX validated: {DOCX_PATH} ({DOCX_PATH.stat().st_size} bytes)")


def main() -> int:
    md = MD_PATH.read_text(encoding="utf-8")
    blocks = parse_markdown(md)
    HTML_PATH.write_text(render_html(blocks), encoding="utf-8", newline="\n")
    build_docx(blocks)
    validate_docx()
    print(f"HTML written: {HTML_PATH} ({HTML_PATH.stat().st_size} bytes)")
    print(f"blocks: {len(blocks)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
