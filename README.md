<div align="center">

<img src="branding/x64dbg-extra-banner.png" width="100%" alt="x64dbg Extra"/>

# x64dbg Extra

<sub>by **S4udiRoot** &amp; **S4udiHa4k3r**</sub>

**An extended build of the x64dbg debugger for Windows, adding a malware-analysis workbench, a step-by-step instruction explainer, and a full English / Arabic interface.**

[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](LICENSE)
![Platform](https://img.shields.io/badge/platform-Windows%20x64-0078d6)
![Qt](https://img.shields.io/badge/Qt-5.15-41cd52)
![Languages](https://img.shields.io/badge/UI-English%20%7C%20العربية-7c4dff)

**English** | [العربية](README.ar.md)

</div>

---

## Overview

x64dbg Extra is built on the source code of [x64dbg](https://github.com/x64dbg/x64dbg). The debugger engine, the plugin system, the command language and the file formats are unchanged, so existing plugins, scripts and databases keep working. On top of the upstream debugger, it adds:

- **Malware Analyzer.** Static and dynamic triage tabs: file identification, PE scanning, behavior and capability mapping (MITRE ATT&CK), IOC extraction, crypto detection, and unpack/dump helpers.
- **Beginner Guide.** Explains the selected instruction in plain language: what it does, its operands with live values, the flags it reads and writes, the stack, and references for common Windows APIs.
- **Bilingual interface.** Every menu, dialog, log message and added feature is available in English and Arabic.
- **Workflow and appearance.** A start page, 17 built-in themes, Theme Studio, a quick theme switcher and an optional on-screen guide character.

> x64dbg Extra is an independent project. It is not affiliated with or endorsed by the official x64dbg team.

## Screenshots

| Start page | Instruction explainer |
| :--: | :--: |
| ![Start page](docs/x64dbg-extra/screenshots/start-page-en.png) | ![Beginner Guide](docs/x64dbg-extra/screenshots/beginner-guide-en.png) |
| **Behavior & capability mapping** | **Recon (static identification)** |
| ![Behavior](docs/x64dbg-extra/screenshots/behavior-en.png) | ![Recon](docs/x64dbg-extra/screenshots/recon-en.png) |

<details>
<summary>Arabic interface</summary>

| Start page | Instruction explainer | Behavior |
| :--: | :--: | :--: |
| ![](docs/x64dbg-extra/screenshots/start-page-ar.png) | ![](docs/x64dbg-extra/screenshots/beginner-guide-ar.png) | ![](docs/x64dbg-extra/screenshots/behavior-ar.png) |

</details>

## Reversing walkthrough

A small demo program ([crackme.c](docs/x64dbg-extra/demo/crackme.c)) checks a password that is stored XOR-encoded. It is started with the wrong password, `letmein123`.

**1. Stop at the comparison.** `RBX` holds the typed password, and `CL` holds the character the program expects: `x`.

![Breakpoint on the comparison](docs/x64dbg-extra/screenshots/reversing-1-breakpoint-en.png)

**2. Read the logic in the graph.** The loop decrypts one byte with the key `0x5A + i`, compares it, and leaves at the first wrong character.

![Graph of check_password](docs/x64dbg-extra/screenshots/reversing-2-graph-en.png)

**3. Ask the Beginner Guide.** It explains the selected instruction with the live values of its operands.

![Beginner Guide explaining cmp](docs/x64dbg-extra/screenshots/reversing-3-explain-en.png)

**4. Recover the password.** A conditional breakpoint copies each expected character over the typed one and logs the result, until `x64dbgRE!!` is accepted.

![Password recovered in the log](docs/x64dbg-extra/screenshots/reversing-4-password-en.png)

## Features

### Malware Analyzer

| Tab | What it does |
| --- | --- |
| **Recon** | Identifies a file **from disk without executing it**. Formats: PE32/PE32+, .NET, ELF, Mach-O, Java, APK, Office, PDF and LNK. It reports the compiler and language from the Rich header and linker version, installers, packers, protectors, obfuscators and bundlers, and lists the file's layers, overlay and embedded executables. It also shows per-section entropy, the checksum, TLS callbacks, and anti-debug, anti-VM and anti-tamper indicators. Optional integration with Detect It Easy. Exports to JSON or HTML, and can open the sample in Windows Sandbox with networking disabled. |
| **Scanner** | Parses the PE image of a loaded module and reports: packer section signatures; writable and executable sections; entry-point anomalies; high-entropy sections; import anomalies and risky imports; crypto constants (AES, SHA-256, MD5, Blowfish, ChaCha20, CRC32). |
| **Behavior & Anti-Analysis** | Maps imported and runtime-resolved APIs, together with code patterns confirmed by the disassembler, to capabilities and MITRE ATT&CK techniques. Each capability comes with a threat score, an explanation, the next analysis step and every piece of evidence. Includes API breakpoint presets for each behavior family. |
| **IOC Hunter** | Extracts indicators from module sections and process memory: URLs, IPs, e-mail addresses, Discord webhooks, Telegram bot tokens, wallet addresses, LOLBin command lines, persistence keys and ransomware notes. |
| **Crypto** | Analyzes a selected buffer: entropy, printable ratio, single- and multi-byte XOR key recovery, Base64, and known algorithm constants. Decrypts the buffer in place with XOR, RC4 or AES. |
| **Unpack & Dump** | Dumps the current module or a memory selection, starts Scylla for import reconstruction, and sets unpacking breakpoints on `VirtualAlloc`, `VirtualProtect`, `WriteProcessMemory`, `NtUnmapViewOfSection` and related APIs. |
| **Guide** | Built-in analyst handbook for the workflow above. |

**Accuracy safeguards.** The analyzers are designed to avoid false positives:

- Windows system files (System32, SysWOW64, WinSxS) are never given a threat score, and their findings are informational only.
- Import and string evidence alone cannot reach the "likely malicious" band.
- The main module is selected automatically for each new debug session.
- Bitcoin and Tron addresses are reported only when their Base58Check or Bech32 checksum is valid.
- Version strings and OIDs are not treated as IP addresses.
- Short algorithm names such as `AES` and `RC4` count only as whole words.
- When a protector name appears only as plain text, it is reported as *possible*, not confirmed.

### Beginner Guide

- **Current Instruction.** Select any line in the Disassembly or Graph view, or right-click it and choose *Explain for beginners*. The guide shows:
  - the instruction's meaning and examples;
  - each operand with its live value;
  - the effect on flags and how conditional jumps evaluate them;
  - the stack;
  - an excerpt from the official instruction reference (`bin/mnemdb.json`).
- **Windows API reference.** Signatures, parameters, return values and notes for common APIs such as `CreateFileW`, `VirtualAlloc`, `LoadLibraryW` and `CreateProcessW`.
- **Learn the Basics.** Registers, flags, the stack, calling conventions and the debugger workflow, explained from scratch.
- Shortcut: **Ctrl+Shift+H**.

### Interface

- **English / Arabic.** Choose the language from the **Languages** menu, then restart. The upstream interface and the engine's log messages are translated through Qt (`x64dbg_ar.qm`). The added features switch language and text direction automatically. Code views (disassembly, dump, registers and stack) always stay left-to-right.
- **Start page.**
  - Open a file, attach to a process, or switch themes.
  - Drop a file on the page to run it or scan it with Recon.
  - Run or Recon any recent file.
- **Themes.**
  - 17 built-in themes.
  - **Theme Studio** edits 16 semantic colors with a live preview, and can generate a theme from an image.
  - **Ctrl+Shift+T** opens a quick switcher with live preview.
  - Optional Cascadia Mono code font.
- **Guide character.** An optional on-screen guide that reacts to debugger events (system breakpoint, entry point, TLS callbacks, exceptions with code explanations, process exit) and to Recon results. To hide it: **View > Show companion**.

## Scope and responsible use

x64dbg Extra is a tool for analyzing malware, reverse engineering your own software, and authorized security assessments.

- **Identification only.** Commercial protectors such as VMProtect, Themida and Enigma are detected and reported, never bypassed. Detecting one shows a licensing notice and writes an entry to the audit log (`bin/audit/analysis-sessions.jsonl`).
- **No debugger concealment.** x64dbg Extra adds no anti-anti-debug or debugger-hiding features. The analyzers report anti-analysis techniques and do not defeat them. The upstream debugger core is unchanged.
- **Isolated analysis.** Run suspicious samples only inside a virtual machine with a snapshot, or in Windows Sandbox (Recon can launch one with networking disabled).

## Building from source

**Requirements**

- Windows 10/11 x64
- Visual Studio 2022 or newer with the *Desktop development with C++* workload
- CMake 3.15 or newer
- Qt 5.15.2 for MSVC x64 (`msvc2019_64`)

**Build**

```powershell
cmake -B build64 -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH=C:\Qt\5.15.2\msvc2019_64
cmake --build build64 --config Release --parallel
```

Replace the generator name with your Visual Studio version (for example `"Visual Studio 18 2026"`). All dependencies (`deps`, TitanEngine, GleeBug, btparser) are included in the repository; no submodule step is required. The binaries are written to `bin\x64\`. Start the debugger with `bin\x64\x64dbg.exe`. The project is generated with [cmkr](https://github.com/build-cpp/cmkr) from `cmake.toml`, and newly added source files are picked up when CMake is re-run.

**Translations**

| Part | Source | Build step |
| --- | --- | --- |
| Upstream interface and engine messages | `src/gui/Translations/x64dbg_ar.ts` | `lrelease src/gui/Translations/x64dbg_ar.ts -qm bin/translations/x64dbg_ar.qm` |
| x64dbg Extra features | `src/gui/Translations/xlang_ar_en.json`, `xlang_en_ar.json` | `python src/gui/Translations/generate_xlang.py` |

See [docs/x64dbg-extra/TRANSLATION.md](docs/x64dbg-extra/TRANSLATION.md) for the full workflow.

## Project layout

| Path | Contents |
| --- | --- |
| `src/gui/Src/Gui/MalwareAnalyzer*` | Malware Analyzer engine and tabs |
| `src/gui/Src/Gui/BeginnerGuideView.*`, `GuideTheme.*` | Beginner Guide |
| `src/gui/Src/Gui/StartPage.*`, `ThemeStudio.*` | Start page, Theme Studio |
| `src/gui/Src/Gui/CompanionWidget.*`, `CompanionEffects.*` | Guide character |
| `src/gui/Src/Utils/XLang.*` | Language selection and the dictionary for the added features |
| `src/gui/Translations/` | Arabic translation sources and the generator |
| `bin/themes/`, `bin/translations/`, `bin/mascot/` | Themes, compiled translation, guide character image |
| `tools/generate-themes.py` | Theme generator |
| `docs/x64dbg-extra/` | Documentation and screenshots |
| `docs/upstream/` | Original x64dbg README |

See [docs/x64dbg-extra/ARCHITECTURE.md](docs/x64dbg-extra/ARCHITECTURE.md) for implementation details, and [CHANGELOG.md](CHANGELOG.md) for the list of changes.

## Credits

<img src="docs/x64dbg-extra/screenshots/about-en.png" width="380" alt="About x64dbg Extra"/>

- All Extra modifications and fixes by [www.1337te4m.online](https://www.1337te4m.online). Powered by **INSPECT TEAM**. Modded by **S4udiRoot**, **S4udiHa4k3r**.
- Based on [x64dbg](https://github.com/x64dbg/x64dbg) by Duncan Ogilvie (mrexodia) and the x64dbg contributors. The original README is kept in [docs/upstream/README.md](docs/upstream/README.md).
- Debugger core: [TitanEngine Community Edition](https://github.com/x64dbg/TitanEngine). Disassembly: [Zydis](https://zydis.re). Assembly: [XEDParse](https://github.com/x64dbg/XEDParse) and [asmjit](https://github.com/asmjit). Import reconstruction: [Scylla](https://github.com/NtQuery/Scylla). JSON: [Jansson](https://www.digip.org/jansson). Compression: [lz4](https://github.com/lz4/lz4).
- Logo: adapted from the x64dbg bug icon by [VisualPharm](https://www.visualpharm.com).
- Instruction reference data: `bin/mnemdb.json` from the upstream project.

## License

x64dbg Extra is distributed under the **GNU General Public License v3.0**, the same license as x64dbg. See [LICENSE](LICENSE). Third-party components keep their own licenses, listed in [docs/licenses.md](docs/licenses.md).
