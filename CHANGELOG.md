# Changelog

All changes are relative to the upstream [x64dbg](https://github.com/x64dbg/x64dbg) snapshot this project is based on.

## x64dbg Extra 1.0.1

### Fixed

- Crash on startup: the Registers panel no longer queries the debugger before it has finished initializing.
- The Arabic interface always uses the project's own full translation.

### Changed

- New logo and application icon.
- The About dialog lists the modding team and the x64dbg copyright.

## x64dbg Extra 1.0

By **S4udiRoot**, with **S4udiHa4k3r**.

### Added

- **Malware Analyzer** tab with seven sub-tabs:
  - **Recon:** on-disk file identification, layer map, overlay and embedded executables, per-section entropy, anti-analysis indicators, Detect It Easy integration, JSON/HTML export, and Windows Sandbox launch.
  - **Scanner:** PE heuristics.
  - **Behavior & Anti-Analysis:** capabilities mapped to MITRE ATT&CK, a threat score, and API breakpoint presets.
  - **IOC Hunter**, **Crypto**, **Unpack & Dump**, and the analyst **Guide**.
- **Beginner Guide** tab:
  - explains the current instruction, its operands, flags and the stack;
  - Windows API reference and "Learn the Basics" pages;
  - *Explain for beginners* context-menu entry in the Disassembly view;
  - shortcut **Ctrl+Shift+H**.
- **English / Arabic interface:**
  - full Arabic translation of the upstream interface and engine messages (`x64dbg_ar.ts`, 3,649 strings);
  - two-way dictionary (`XLang`) for the added features, with automatic text direction.
- **Start page:** quick actions, drop a file to run it or scan it, recent files with Run and Recon buttons.
- **Themes:** 16 new themes (17 in total, with Dark).
  - **Theme Studio:** semantic color editor, live preview, theme from image.
  - Quick theme switcher (**Ctrl+Shift+T**).
  - Optional Cascadia Mono code font.
- **Guide character:** optional on-screen guide that reacts to breakpoints, exceptions, process exit and Recon results.
- **Branding:** new application icon, window title *x64dbg Extra*, and an updated About dialog that keeps the upstream credits.
- **Audit log** of analysis sessions (`bin/audit/analysis-sessions.jsonl`), and a notice when a commercial protector is detected.

### Accuracy

- Windows system modules are recognized. They get no threat score, and their findings are informational.
- The behavior score is capped without disassembler-confirmed evidence, and string-only evidence counts half.
- The main module is selected automatically for each debug session. Results from the previous session are cleared.
- Cryptocurrency addresses are validated with Base58Check / Bech32(m) checksums.
- Version strings and OIDs are no longer reported as IP addresses.
- Telegram bot tokens use a strict format.
- Generic API names (`MiniDumpWriteDump`, `GetAsyncKeyState`, ...) are reported at a lower severity, separately from confirmed behavior.
- Crypto markers must match whole words.
- A protector name that appears only as a string is reported as *possible*.
- A resource-only DLL without imports is no longer flagged.

### Changed

- The upstream README moved to `docs/upstream/`.
- The GUI target is built with `/utf-8`.
- Numbers, dates and times follow the selected interface language instead of the Windows region.
- Third-party submodules (`deps`, `btparser`, `TitanEngine`, `GleeBug`) are included as regular folders, so a single clone builds without extra steps.

### Scope

- No anti-anti-debug or debugger-hiding features are added. The analyzers report anti-analysis techniques and do not defeat them.

---

<div dir="rtl">

## ملخص بالعربية

- **مضاف:**
  - تبويب Malware Analyzer بسبعة تبويبات فرعية (Recon وScanner وBehavior وIOC Hunter وCrypto وUnpack & Dump وGuide).
  - دليل المبتدئين لشرح التعليمات ودوال Windows.
  - واجهة كاملة بالعربية والإنجليزية.
  - صفحة البداية.
  - 16 ثيمًا جديدًا مع Theme Studio والمبدّل السريع.
  - الشخصية المرشدة.
  - الأيقونة والهوية الجديدة.
  - سجل تدقيق لجلسات التحليل.
- **الدقة:**
  - ملفات النظام لا تُعطى درجة خطورة.
  - الدرجة محدودة ما لم يؤكد المفكك وجود دليل في الشيفرة.
  - البرنامج الرئيسي يُختار تلقائيًا في كل جلسة.
  - عناوين المحافظ يُتحقق من صحة رموزها.
  - أرقام الإصدارات لا تُعامل كعناوين IP.
  - الأسماء العامة للدوال تُعرض بدرجة خطورة أقل.
- **النطاق:** لا تُضاف أي ميزات لإخفاء المصحح. أدوات التحليل تُبلغ عن تقنيات مقاومة التحليل ولا تعطّلها.

</div>
