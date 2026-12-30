<div align="center">

<img src="branding/x64dbg-extra-banner.png" width="100%" alt="x64dbg Extra"/>

# x64dbg Extra

<sub>تطوير **S4udiRoot** بمشاركة **S4udiHacker**</sub>

**نسخة موسّعة من مصحح x64dbg لنظام Windows، تضيف منصة لتحليل البرمجيات الخبيثة، وشرحًا تفصيليًا للتعليمات خطوة بخطوة، وواجهة كاملة باللغتين العربية والإنجليزية.**

[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](LICENSE)
![Platform](https://img.shields.io/badge/platform-Windows%20x64-0078d6)
![Qt](https://img.shields.io/badge/Qt-5.15-41cd52)
![Languages](https://img.shields.io/badge/UI-English%20%7C%20العربية-7c4dff)

[English](README.md) | **العربية**

</div>

<div dir="rtl">

---

## نظرة عامة

يعتمد x64dbg Extra على الشيفرة المصدرية لمشروع [x64dbg](https://github.com/x64dbg/x64dbg). لم يتغير شيء في محرك التصحيح، ولا في نظام الإضافات، ولا في لغة الأوامر، ولا في صيغ الملفات. لذلك تبقى الإضافات والسكربتات وقواعد البيانات الحالية تعمل كما هي. ويضيف فوق المصحح الأصلي:

- **Malware Analyzer:** تبويبات للفرز الثابت والديناميكي، تشمل:
  - التعرف على الملف وفحص بنية PE.
  - ربط السلوكيات والقدرات بتقنيات MITRE ATT&CK.
  - استخراج مؤشرات الاختراق (IOC).
  - كشف التشفير.
  - أدوات فك الضغط وتفريغ الذاكرة.
- **دليل المبتدئين:** يشرح التعليمة المحددة بلغة واضحة:
  - وظيفتها.
  - معاملاتها مع قيمها الحية.
  - الأعلام التي تقرؤها وتغيّرها.
  - حالة المكدس.
  - مرجعًا لدوال Windows الشائعة.
- **واجهة ثنائية اللغة:** القوائم والنوافذ ورسائل السجل والميزات المضافة كلها متاحة بالعربية والإنجليزية.
- **سير العمل والمظهر:** صفحة بداية، و17 ثيمًا جاهزًا، و Theme Studio، ومبدّل سريع للثيمات، وشخصية مرشدة اختيارية على الشاشة.

> x64dbg Extra مشروع مستقل، وليس تابعًا لفريق x64dbg الرسمي ولا معتمدًا منه.

## لقطات الشاشة

</div>

| صفحة البداية | شرح التعليمة |
| :--: | :--: |
| ![صفحة البداية](docs/x64dbg-extra/screenshots/start-page-ar.png) | ![دليل المبتدئين](docs/x64dbg-extra/screenshots/beginner-guide-ar.png) |
| **تحليل السلوك والقدرات** | **الواجهة الإنجليزية** |
| ![Behavior](docs/x64dbg-extra/screenshots/behavior-ar.png) | ![English](docs/x64dbg-extra/screenshots/start-page-en.png) |

<div dir="rtl">

## مثال عملي: هندسة عكسية خطوة بخطوة

برنامج تجريبي صغير ([crackme.c](docs/x64dbg-extra/demo/crackme.c)) يتحقق من كلمة مرور مخزّنة بتشفير XOR. شُغّل هنا بكلمة مرور خاطئة: `letmein123`.

**1. التوقف عند المقارنة.** يحمل `RBX` كلمة المرور المكتوبة، ويحمل `CL` الحرف الذي يتوقعه البرنامج: `x`.

![نقطة توقف عند المقارنة](docs/x64dbg-extra/screenshots/reversing-1-breakpoint-en.png)

**2. قراءة المنطق من المخطط.** تفك الحلقة تشفير بايت واحد بالمفتاح `0x5A + i`، ثم تقارنه، وتخرج عند أول حرف خاطئ.

![مخطط الدالة check_password](docs/x64dbg-extra/screenshots/reversing-2-graph-en.png)

**3. دليل المبتدئين.** يشرح التعليمة المحددة مع القيم الحية لمعاملاتها.

![دليل المبتدئين يشرح cmp](docs/x64dbg-extra/screenshots/reversing-3-explain-en.png)

**4. استخراج كلمة المرور.** تنسخ نقطة توقف شرطية كل حرف متوقع فوق الحرف المكتوب وتسجّل النتيجة، حتى تُقبل `x64dbgRE!!`.

![كلمة المرور في السجل](docs/x64dbg-extra/screenshots/reversing-4-password-en.png)

## المزايا

### Malware Analyzer

| التبويب | الوظيفة |
| --- | --- |
| **Recon** | يتعرّف على الملف **من القرص دون تشغيله**. الصيغ المدعومة: PE32/PE32+ و.NET وELF وMach-O وJava وAPK وOffice وPDF وLNK. يحدد المترجم ولغة البرمجة من ترويسة Rich وإصدار الرابط، ويكشف المثبّتات والمضغِّطات والحمايات والمُعمّيات والمُجمِّعات. يعرض طبقات الملف والـ Overlay والملفات التنفيذية المضمّنة، والإنتروبيا لكل قسم، والـ checksum، ودوال TLS. ويعرض كذلك مؤشرات مضادات التصحيح والأجهزة الافتراضية والعبث. يتكامل اختياريًا مع Detect It Easy، ويصدّر النتائج بصيغة JSON أو HTML، ويمكنه فتح العيّنة في Windows Sandbox مع تعطيل الشبكة. |
| **Scanner** | يحلل صورة PE لوحدة محمّلة ويعرض: تواقيع أقسام المضغِّطات، والأقسام القابلة للكتابة والتنفيذ معًا، والشذوذ في نقطة الدخول، والأقسام عالية الإنتروبيا، والشذوذ في الاستيراد والدوال المستوردة الخطرة، وثوابت التشفير (AES وSHA-256 وMD5 وBlowfish وChaCha20 وCRC32). |
| **Behavior & Anti-Analysis** | يربط الدوال المستوردة والمحلولة وقت التشغيل، مع أنماط الشيفرة التي يؤكدها المفكك، بالقدرات وتقنيات MITRE ATT&CK. لكل قدرة درجة خطورة وشرح والخطوة التالية في التحليل وجميع أدلتها. ويوفّر مجموعات جاهزة من نقاط التوقف على الدوال لكل عائلة سلوك. |
| **IOC Hunter** | يستخرج المؤشرات من أقسام الوحدات ومن ذاكرة العملية: الروابط، وعناوين IP، والبريد الإلكتروني، و Discord webhooks، وتوكنات بوتات Telegram، وعناوين المحافظ، وأوامر LOLBin، ومفاتيح الثبات، ورسائل الفدية. |
| **Crypto** | يحلل مقطعًا محددًا من البيانات: الإنتروبيا، ونسبة الأحرف القابلة للطباعة، واستعادة مفتاح XOR (بايت واحد أو مفتاح متكرر)، وBase64، وثوابت الخوارزميات المعروفة. ويفك تشفير المقطع مباشرة بـ XOR أو RC4 أو AES. |
| **Unpack & Dump** | يفرّغ الوحدة الحالية أو جزءًا محددًا من الذاكرة، ويشغّل Scylla لإعادة بناء جدول الاستيراد، ويضع نقاط توقف فك الضغط على `VirtualAlloc` و`VirtualProtect` و`WriteProcessMemory` و`NtUnmapViewOfSection` والدوال المرتبطة بها. |
| **Guide** | دليل مدمج يشرح للمحلل خطوات العمل السابقة. |

**ضمانات دقة النتائج:** صُمّمت أدوات التحليل لتجنب الإنذارات الكاذبة:

- ملفات Windows الأصلية (System32 وSysWOW64 وWinSxS) لا تُعطى درجة خطورة أبدًا، ونتائجها للمعلومة فقط.
- أدلة الاستيراد والنصوص وحدها لا تكفي للوصول إلى تصنيف "خبيث على الأرجح".
- يُختار البرنامج الرئيسي تلقائيًا في كل جلسة تصحيح جديدة.
- لا تُعرض عناوين Bitcoin وTron إلا إذا صحّ رمز التحقق الخاص بها (Base58Check أو Bech32).
- أرقام الإصدارات ومعرّفات OID لا تُعامل كعناوين IP.
- الأسماء القصيرة للخوارزميات مثل `AES` و`RC4` لا تُحتسب إلا ككلمة كاملة.
- اسم الحماية الذي يظهر كنص عادي فقط يُعرض كاحتمال، لا كاكتشاف مؤكد.

### دليل المبتدئين

- **شرح التعليمة الحالية:** حدّد أي سطر في نافذة التفكيك (Disassembly) أو الرسم البياني (Graph)، أو انقر بالزر الأيمن واختر *Explain for beginners*. يعرض الدليل:
  - معنى التعليمة وأمثلة عليها.
  - كل معامل مع قيمته الحية.
  - أثر التعليمة على الأعلام، وكيف تقيّمها القفزات الشرطية.
  - حالة المكدس.
  - مقتطفًا من المرجع الرسمي للتعليمات (`bin/mnemdb.json`).
- **مرجع دوال Windows:** التوقيع والمعاملات والقيمة المُرجعة وملاحظات لدوال شائعة، مثل `CreateFileW` و`VirtualAlloc` و`LoadLibraryW` و`CreateProcessW`.
- **تعلّم الأساسيات:** شرح من الصفر للمسجلات والأعلام والمكدس وأعراف الاستدعاء وطريقة العمل في المصحح.
- الاختصار: **Ctrl+Shift+H**.

### الواجهة

- **العربية / الإنجليزية:** تُختار اللغة من قائمة **Languages** ثم يُعاد تشغيل البرنامج.
  - تُترجم الواجهة الأصلية ورسائل المحرك عبر Qt (`x64dbg_ar.qm`).
  - تتبدّل لغة الميزات المضافة واتجاه نصوصها تلقائيًا.
  - تبقى نوافذ الشيفرة (التفكيك والتفريغ والمسجلات والمكدس) من اليسار إلى اليمين دائمًا.
- **صفحة البداية:** فتح ملف، والارتباط بعملية، وتبديل الثيم. يمكن إفلات ملف لتشغيله أو فحصه بـ Recon، وفي قائمة الملفات الأخيرة زر تشغيل وزر Recon لكل ملف.
- **الثيمات:** 17 ثيمًا جاهزًا.
  - **Theme Studio:** تحرير 16 لونًا دلاليًا مع معاينة حية، وإنشاء ثيم من صورة.
  - **Ctrl+Shift+T:** مبدّل سريع مع معاينة حية.
  - خط Cascadia Mono اختياري للشيفرة.
- **الشخصية المرشدة:** شخصية اختيارية تعلّق على أحداث المصحح ونتائج Recon:
  - نقطة توقف النظام ونقطة الدخول ودوال TLS.
  - الاستثناءات مع شرح أكوادها.
  - انتهاء العملية.

  لإخفائها: **View > Show companion**.

## نطاق الاستخدام المسؤول

x64dbg Extra أداة لتحليل البرمجيات الخبيثة، والهندسة العكسية لبرامجك الخاصة، والتقييمات الأمنية المصرّح بها.

- **التعرّف فقط:** الحمايات التجارية مثل VMProtect وThemida وEnigma تُكتشف ويُبلَّغ عنها، ولا يجري تجاوزها. عند اكتشاف إحداها يظهر تنبيه بشأن الترخيص، ويُضاف قيد إلى سجل التدقيق (`bin/audit/analysis-sessions.jsonl`).
- **لا إخفاء للمصحح:** لا يضيف x64dbg Extra أي ميزات Anti-Anti-Debug أو لإخفاء المصحح. أدوات التحليل تُبلغ عن تقنيات مقاومة التحليل ولا تعطّلها، ونواة المصحح الأصلية لم تُعدَّل.
- **تحليل معزول:** شغّل العيّنات المشبوهة فقط داخل جهاز افتراضي مع لقطة (snapshot)، أو داخل Windows Sandbox. يستطيع Recon فتحه مع تعطيل الشبكة.

## البناء من المصدر

**المتطلبات**

- Windows 10/11 بمعمارية x64
- Visual Studio 2022 أو أحدث مع حزمة *Desktop development with C++*
- CMake 3.15 أو أحدث
- Qt 5.15.2 لـ MSVC x64 (`msvc2019_64`)

**الأوامر**

</div>

```powershell
cmake -B build64 -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH=C:\Qt\5.15.2\msvc2019_64
cmake --build build64 --config Release --parallel
```

<div dir="rtl">

استبدل اسم المولّد بإصدار Visual Studio لديك (مثل `"Visual Studio 18 2026"`). جميع الاعتماديات (`deps` وTitanEngine وGleeBug وbtparser) مضمّنة في المستودع، ولا حاجة لخطوة submodules. تُكتب الملفات الناتجة في `bin\x64\`، ويُشغَّل المصحح من `bin\x64\x64dbg.exe`. يُولَّد المشروع بأداة [cmkr](https://github.com/build-cpp/cmkr) من `cmake.toml`، والملفات المصدرية الجديدة تُضاف تلقائيًا عند إعادة تشغيل CMake.

**الترجمة**

| الجزء | المصدر | خطوة البناء |
| --- | --- | --- |
| الواجهة الأصلية ورسائل المحرك | `src/gui/Translations/x64dbg_ar.ts` | `lrelease src/gui/Translations/x64dbg_ar.ts -qm bin/translations/x64dbg_ar.qm` |
| ميزات x64dbg Extra | `src/gui/Translations/xlang_ar_en.json` و`xlang_en_ar.json` | `python src/gui/Translations/generate_xlang.py` |

تفاصيل سير عمل الترجمة في [docs/x64dbg-extra/TRANSLATION.md](docs/x64dbg-extra/TRANSLATION.md).

## هيكل المشروع

| المسار | المحتوى |
| --- | --- |
| `src/gui/Src/Gui/MalwareAnalyzer*` | محرك Malware Analyzer وتبويباته |
| `src/gui/Src/Gui/BeginnerGuideView.*` و`GuideTheme.*` | دليل المبتدئين |
| `src/gui/Src/Gui/StartPage.*` و`ThemeStudio.*` | صفحة البداية و Theme Studio |
| `src/gui/Src/Gui/CompanionWidget.*` و`CompanionEffects.*` | الشخصية المرشدة |
| `src/gui/Src/Utils/XLang.*` | اختيار اللغة وقاموس الميزات المضافة |
| `src/gui/Translations/` | مصادر الترجمة العربية وأداة التوليد |
| `bin/themes/` و`bin/translations/` و`bin/mascot/` | الثيمات، والترجمة المبنية، وصورة الشخصية |
| `tools/generate-themes.py` | مولّد الثيمات |
| `docs/x64dbg-extra/` | التوثيق ولقطات الشاشة |
| `docs/upstream/` | ملف README الأصلي لـ x64dbg |

تفاصيل التنفيذ في [docs/x64dbg-extra/ARCHITECTURE.md](docs/x64dbg-extra/ARCHITECTURE.md)، وسجل التغييرات في [CHANGELOG.md](CHANGELOG.md).

## الشكر والنسب

- **x64dbg Extra** من تطوير **S4udiRoot** بمشاركة **S4udiHacker**.
- مبني على [x64dbg](https://github.com/x64dbg/x64dbg) من تطوير Duncan Ogilvie (mrexodia) والمساهمين في المشروع. ملف README الأصلي محفوظ في [docs/upstream/README.md](docs/upstream/README.md).
- الشعار: معدّل من أيقونة x64dbg الأصلية من تصميم [VisualPharm](https://www.visualpharm.com).
- المكتبات المستخدمة:
  - نواة التصحيح: [TitanEngine Community Edition](https://github.com/x64dbg/TitanEngine)
  - التفكيك: [Zydis](https://zydis.re)
  - التجميع: [XEDParse](https://github.com/x64dbg/XEDParse) و[asmjit](https://github.com/asmjit)
  - إعادة بناء الاستيراد: [Scylla](https://github.com/NtQuery/Scylla)
  - JSON: [Jansson](https://www.digip.org/jansson)
  - الضغط: [lz4](https://github.com/lz4/lz4)

## الترخيص

يُوزَّع x64dbg Extra بموجب رخصة **GNU General Public License v3.0**، وهي نفس رخصة x64dbg. راجع ملف [LICENSE](LICENSE). تحتفظ مكونات الطرف الثالث برخصها الخاصة، وهي مذكورة في [docs/licenses.md](docs/licenses.md).

</div>
