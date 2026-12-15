# Architecture

All x64dbg Extra features live in the GUI layer (`src/gui`). The debugger core (`src/dbg`), the bridge (`src/bridge`) and the plugin SDK are not modified. The features use only the existing `Dbg*` / `Bridge*` APIs, so x64dbg plugins and scripts are unaffected.

## Malware Analyzer

| File | Responsibility |
| --- | --- |
| `MalwareAnalyzerScan.h` | Public data model (`Finding`, `PeInfo`, `Section`, `Capability`, `BehaviorReport`, `CryptoAnalysis`, `ApiBreakpointPreset`) and entry points |
| `MalwareAnalyzerInternal.h` | Shared helpers: crypto pattern tables, `isWindowsSystemModule()` |
| `MalwareAnalyzerCommon.cpp` | Severity names and colors, address formatting, memory reads |
| `MalwareAnalyzerPe.cpp` | `parsePe()`, `scanModule()`, `packerVerdict()`: PE parsing, section, entry-point and import heuristics |
| `MalwareAnalyzerProcess.cpp` | `enumerateModules()`, `scanProcessMemory()` |
| `MalwareAnalyzerIocs.cpp` | IOC extraction with validation (Base58Check, Bech32/Bech32m, IPv4 sanity, token formats) |
| `MalwareAnalyzerCrypto.cpp` | Entropy, XOR detection (single-byte and repeating key), Base64, constants; XOR/RC4/AES decryption |
| `MalwareAnalyzerBehavior.cpp` | `analyzeBehavior()`: capability rules, MITRE ATT&CK mapping, disassembler-confirmed code patterns, scoring, API breakpoint presets |
| `MalwareAnalyzerRecon.h/.cpp` | `Recon::analyzeFile()`: on-disk identification (formats, compilers, installers, packers, protectors, obfuscators), Detect It Easy integration, JSON/HTML export, audit log |
| `MalwareAnalyzerView.h/.cpp` | Main tab widget, module list, Scanner and IOC tabs, automatic analysis on new debug sessions |
| `MalwareAnalyzerViewBehavior.cpp` | Behavior & Anti-Analysis tab |
| `MalwareAnalyzerViewTools.cpp` | Crypto, Unpack & Dump and Guide tabs |
| `MalwareAnalyzerReconView.h/.cpp` | Recon tab |

**Scoring model**

- Every finding carries a severity: Info, Low, Medium, High or Critical.
- The behavior score is the sum of the capability weights. Evidence that comes only from strings counts half. When no capability has evidence confirmed by the disassembler (code patterns), the score is capped at 55, below the "likely malicious" band.
- Modules under `%SystemRoot%` (System32, SysWOW64, WinSxS) are recognized by `Internal::isWindowsSystemModule()`. Their score is 0, and their findings and IOCs are reported as Info.
- Analysis runs on a worker thread with a stop callback. Each new debug session resets the cached results, and the main module is selected automatically. If the debugger has not reported the main module yet, the first `.exe` module outside `%SystemRoot%` is used.

## Beginner Guide

| File | Responsibility |
| --- | --- |
| `BeginnerGuideView.h/.cpp` | Instruction explainer, Windows API reference, "Learn the Basics" pages |
| `GuideTheme.h/.cpp` | Colors derived from the active theme, shared with the guide character |

The explainer reads the selected address through `DbgDisasmAt` / `DbgGetRegDumpEx`, combines a built-in rule set with `bin/mnemdb.json`, and renders HTML in a `QTextBrowser`. `CPUDisassembly` emits `explainInstruction(duint)`, which `MainWindow::explainInstructionSlot` routes to the guide.

## Interface

| File | Responsibility |
| --- | --- |
| `StartPage.h/.cpp` | Start page shown over the CPU tab when no process is being debugged |
| `ThemeStudio.h/.cpp` | Theme editor, image palette extraction, quick theme switcher |
| `CompanionWidget.h/.cpp`, `CompanionEffects.h/.cpp` | Guide character: movement, reactions to debugger events and Recon results |
| `src/gui/Src/Utils/XLang.h/.cpp` | Language selection and dictionary for the added features (see [TRANSLATION.md](TRANSLATION.md)) |
| `tools/generate-themes.py` | Generates the bundled themes from `bin/themes/Dark` |

## Runtime files

| Path | Contents |
| --- | --- |
| `bin/themes/<name>/` | Themes (`style.css`, `style.ini`, icons). Themes created with Theme Studio also store `palette.ini`. |
| `bin/translations/x64dbg_ar.qm` | Compiled Arabic translation |
| `bin/mascot/mascot.png` | Guide character image. Optional frames: `walk1.png`, `walk2.png`, `sit.png`, `talk.png` |
| `bin/audit/analysis-sessions.jsonl` | Analysis audit log, created at runtime |
| `bin/die/` | Optional location for Detect It Easy (`diec.exe`) |

## Build integration

- New sources are listed in `cmake.toml` / `CMakeLists.txt` under the `gui` target.
- The `gui` target is compiled with `/utf-8` so that UTF-8 source literals are read correctly regardless of the system code page.
