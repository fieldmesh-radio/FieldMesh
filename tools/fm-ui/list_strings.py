#!/usr/bin/env python3
"""List every UI text of the FieldMesh 2.4 UI (the table to translate for 2.5, see FmTr.h).

Finds texts marked FM_T("..."), key hints {FM_KEY_*, "..."}, menu items, frame titles,
empty states and toasts in the building kit, ui-new and the repeater menu.
  python3 tools/fm-ui/list_strings.py            -> one text per line
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FILES = sorted((ROOT / 'src/helpers/ui/fieldmesh').glob('Fm*.h')) + [
    ROOT / 'examples/companion_radio/ui-new/UITask.cpp',
    ROOT / 'examples/companion_radio/QuickReplies.h',
    ROOT / 'examples/simple_repeater/FieldMeshUI.cpp',
]
SKIP = {'FmFontData.h', 'FmIconData.h'}
STR = r'"((?:[^"\\]|\\.)*)"'
PATTERNS = [
    r'FM_T\(' + STR + r'\)',
    r'\{\s*FM_KEY_\w+,\s*' + STR,                     # key hints
    r'\{\s*' + STR + r',\s*&fmIcon16_',               # menu items
    r'(?:showAlert|fmDrawToast|fmSubFrame|fmDrawEmpty)\([^;]*?' + STR,
    r'return ' + STR + r';\s*$',                       # page titles
    r'strcpy\(_fm_msg,\s*[^;]*?' + STR,
    r'hint = [^;]*?' + STR,
]


def main():
    seen = []
    for f in FILES:
        if f.name in SKIP or not f.exists():
            continue
        for line in f.read_text(encoding='utf-8').splitlines():
            if line.strip().startswith('//'):
                continue
            for p in PATTERNS:
                for m in re.finditer(p, line):
                    t = m.group(1)
                    if t and re.search('[A-Za-z]', t) and t not in seen:
                        seen.append(t)
            # second string of a conditional (a ? "x" : "y") inside alerts / hints
            if re.search(r'showAlert|_fm_msg|hint =|FM_T', line):
                for t in re.findall(r'\?\s*' + STR + r'\s*:\s*' + STR, line):
                    for x in t:
                        if re.search('[A-Za-z]', x) and x not in seen:
                            seen.append(x)
    for t in seen:
        print(t)
    print('%d texts' % len(seen), file=sys.stderr)


if __name__ == '__main__':
    main()
