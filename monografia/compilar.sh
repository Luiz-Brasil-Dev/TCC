#!/bin/bash
# Compila a monografia: pdflatex → bibtex → makeglossaries → pdflatex ×2. Saída em build/main.pdf.
set -e
cd "$(dirname "$0")"
mkdir -p build
run() { pdflatex -interaction=nonstopmode -halt-on-error -output-directory=build main.tex > build/pdflatex.out || { grep -A5 '^!' build/main.log; exit 1; }; }
run
(cd build && BIBINPUTS=..: bibtex main > bibtex.out || { cat bibtex.out; exit 1; })
(cd build && makeglossaries main > glossarios.out)
run; run; run
grep -i "undefined" build/main.log || true
grep "Output written" build/main.log
