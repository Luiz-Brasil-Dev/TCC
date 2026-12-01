#!/usr/bin/env python3
"""Gera docs/prioridades/pdf/<doc>.pdf a partir dos p*.md (pandoc → HTML → WeasyPrint).

Uso (precisa de `pip install pypandoc_binary weasyprint` no .venv):
    .venv/bin/python docs/prioridades/gerar_pdf.py            # todos os p*.md
    .venv/bin/python docs/prioridades/gerar_pdf.py p2_escala_ground_truth.md
"""
import re
import sys
from pathlib import Path

import pypandoc
import weasyprint

SRC = Path(__file__).resolve().parent
OUT = SRC / "pdf"
CSS = """
@page { size: A4; margin: 20mm 18mm 20mm 18mm;
  @bottom-center { content: counter(page) " / " counter(pages); font: 8.5pt 'DejaVu Sans'; color: #667; }
  @top-right { content: "TCC — particionador twins · reunião com o orientador"; font: 8pt 'DejaVu Sans'; color: #889; } }
html { font-family: 'DejaVu Serif', serif; font-size: 10pt; line-height: 1.45; color: #1b2230; }
h1 { font-family: 'DejaVu Sans'; font-size: 17pt; color: #1d3f8f; margin: 0 0 10pt; line-height: 1.2; }
h2 { font-family: 'DejaVu Sans'; font-size: 13pt; color: #1d3f8f; margin: 16pt 0 6pt; border-bottom: 0.6pt solid #c9d3e6; padding-bottom: 2pt; }
h3 { font-family: 'DejaVu Sans'; font-size: 11pt; margin: 12pt 0 4pt; }
h2, h3 { page-break-after: avoid; }
p { margin: 0 0 6pt; } ul, ol { margin: 0 0 6pt; padding-left: 16pt; } li { margin: 0 0 2pt; }
a { color: #1d3f8f; text-decoration: none; }
code { font-family: 'DejaVu Sans Mono'; font-size: 8.3pt; background: #eef1f6; padding: 0 2pt; }
pre { background: #eef1f6; padding: 6pt 8pt; font-size: 7.6pt; line-height: 1.35; white-space: pre-wrap; word-wrap: break-word; page-break-inside: avoid; }
pre code { background: none; padding: 0; font-size: 7.6pt; }
blockquote { page-break-inside: avoid; margin: 8pt 0 12pt; padding: 8pt 12pt; border: 1pt solid #1d3f8f; border-left: 4pt solid #1d3f8f; background: #f1f4fb; }
blockquote, blockquote p, blockquote strong { color: #1b2230 !important; font-style: normal; }
blockquote pre { background: #ffffff; border: 0.4pt solid #c9d3e6; font-size: 7.9pt; }
blockquote pre code { font-size: 7.9pt; }
pre.destaque, pre.destaque code { font-size: 10pt; line-height: 1.6; font-weight: bold; color: #10306f; }
h2.resumo { page-break-before: always; }
table { border-collapse: collapse; width: 100%; margin: 4pt 0 10pt; font-family: 'DejaVu Sans'; font-size: 7.6pt; line-height: 1.3; page-break-inside: auto; }
tr { page-break-inside: avoid; }
th { background: #e6ebf5; text-align: left; font-weight: bold; hyphens: auto; }
th, td { border: 0.4pt solid #c9d3e6; padding: 2.5pt 4pt; vertical-align: top; }
table.larga { font-size: 6.3pt; } table.larga th, table.larga td { padding: 1.5pt 2pt; }
"""


def links(md: str) -> str:
    # p?_*.md → PDF irmão; links para fora de docs/prioridades viram texto (o orientador não tem o repositório).
    md = re.sub(r"\]\((p\d_\w+)\.md(#[^)]*)?\)", r"](\1.pdf)", md)
    md = re.sub(r"\[([^\]]+)\]\((\.\./)+[^)]*\)", r"\1", md)
    return md


def convert(path: Path) -> Path:
    md = links(path.read_text(encoding="utf-8"))
    html = pypandoc.convert_text(md, "html5", format="gfm", extra_args=["--standalone", "--metadata", f"title={path.stem}"])
    html = re.sub(r"<header[^>]*>.*?</header>", "", html, flags=re.S)  # o título já é o H1 do arquivo
    html = re.sub(r"<html[^>]*>", '<html lang="pt-BR">', html, count=1)

    def marca(m):  # tabelas com 9+ colunas: fonte menor para caber em A4
        cols = len(re.findall(r"<th", m.group(0).split("</tr>")[0]))
        return m.group(0).replace("<table>", '<table class="larga">', 1) if cols >= 9 else m.group(0)

    html = re.sub(r"<table>.*?</table>", marca, html, flags=re.S)
    # fórmulas aproximadas (com ≈) em destaque; o quadro de resumo da complexidade abre página
    html = re.sub(r"<pre>(<code>[^<]*≈[^<]*</code>)</pre>", r'<pre class="destaque">\1</pre>', html)
    html = re.sub(r'<h2 id="complexidade-total-do-particionador-resumo">', '<h2 class="resumo" id="resumo">', html)
    OUT.mkdir(exist_ok=True)
    out = OUT / (path.stem + ".pdf")
    weasyprint.HTML(string=html, base_url=str(SRC)).write_pdf(out, stylesheets=[weasyprint.CSS(string=CSS)])
    return out


if __name__ == "__main__":
    alvos = [SRC / a for a in sys.argv[1:]] or sorted(SRC.glob("p[0-9]_*.md"))
    for a in alvos:
        print(convert(a))
