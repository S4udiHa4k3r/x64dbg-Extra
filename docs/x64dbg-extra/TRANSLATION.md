# Translation workflow

x64dbg Extra ships a complete English and Arabic interface. Two mechanisms are involved.

## 1. Upstream interface and engine messages (Qt `.ts` / `.qm`)

The menus, dialogs and views inherited from x64dbg use `tr()`. Engine log messages use `QT_TRANSLATE_NOOP("DBG", ...)`, which the GUI translates through `GuiTranslateText`.

| File | Role |
| --- | --- |
| `src/gui/Translations/x64dbg_ar.ts` | Arabic translation source (Qt Linguist format) |
| `bin/translations/x64dbg_ar.qm` | Compiled translation loaded at startup |

When the language is set to `ar` (or `ar_SA`, etc.), `main.cpp` loads `x64dbg_<locale>.qm` from `bin/translations`. `QTranslator` falls back from `ar_SA` to `ar`.

**Refresh after source changes**

```powershell
C:\Qt\5.15.2\msvc2019_64\bin\lupdate.exe -no-obsolete -locations none -recursive src/gui/Src src/dbg -target-language ar -ts src/gui/Translations/x64dbg_ar.ts
```

Translate the new entries in Qt Linguist, then compile:

```powershell
C:\Qt\5.15.2\msvc2019_64\bin\lrelease.exe src/gui/Translations/x64dbg_ar.ts -qm bin/translations/x64dbg_ar.qm
```

## 2. x64dbg Extra features (`XLang`)

The added features (Malware Analyzer, Beginner Guide, start page, Theme Studio, guide character) contain long technical texts and HTML pages. These are translated through a compiled-in, two-way dictionary instead of `.qm` files.

| File | Role |
| --- | --- |
| `src/gui/Src/Utils/XLang.h/.cpp` | `XLang::isArabic()`, `XLang::dir()`, `XLang::pick()`, `XLang::fixDirection()`, `xtr()` |
| `src/gui/Translations/xlang_ar_en.json` | Arabic source text → English (used in English mode) |
| `src/gui/Translations/xlang_en_ar.json` | English source text → Arabic (used in Arabic mode) |
| `src/gui/Translations/generate_xlang.py` | Generates `XLangArEn.inc` and `XLangEnAr.inc` |
| `src/gui/Src/Utils/XLangArEn.inc`, `XLangEnAr.inc` | Generated tables (do not edit by hand) |

**Rules**

- A source text may be written in either language. `xtr(text)` returns the entry from the table for the active language, or the text unchanged when no entry exists.
- Wrap literals at the point of display: `xtr(QStringLiteral("..."))`. For text built from tables, call `xtr()` on the table value when it is shown.
- `XLang::isArabic()` is `true` when `Engine/Language` starts with `ar`. The value is cached; a language change takes effect after restart, as in upstream x64dbg.
- HTML pages are written right-to-left. In English mode, wrap them with `XLang::fixDirection(html)`, which converts `dir="rtl"`, `direction: rtl` and `text-align: right` to their left-to-right equivalents.
- Code views (disassembly, dump, registers, stack) are always left-to-right.

**Regenerate after editing a JSON file**

```powershell
python src/gui/Translations/generate_xlang.py
```

The generator escapes C string literals, avoids trigraph sequences, splits long literals to stay within MSVC limits, and writes UTF-8 with BOM. The GUI target is compiled with `/utf-8`.

## Adding another language

1. Create `src/gui/Translations/x64dbg_<lang>.ts` with `lupdate` and compile it to `bin/translations/x64dbg_<lang>.qm`. It appears in the **Languages** menu automatically.
2. For the x64dbg Extra features, add a table for the new language in `XLang.cpp` and extend `generate_xlang.py`.
