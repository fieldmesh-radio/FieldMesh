#pragma once
#include "FmFont.h"   // FM_NOINLINE
// FieldMesh UI: texts. Every text the UI shows is written in English in the code and marked:
//   FM_T("...")  - translated where it is used (also format strings: FM_T("%d online"))
//   texts handed to the kit as data (titles, hints, menu items, empty states, toasts) are translated
//   by the kit when it draws them, so static tables can keep plain literals.
// 2.4: English only, fmTr() returns the text unchanged (no cost).
// 2.5: fmTr() looks the text up in the table of the selected language and falls back to English;
//      names and other data are never in a table and so pass through unchanged.
// tools/fm-ui/list_strings.py lists all marked texts (the table to translate).

FM_NOINLINE inline const char* fmTr(const char* s) { return s; }
#define FM_T(s) fmTr(s)
