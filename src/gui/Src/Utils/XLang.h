#pragma once

#include <QString>

// Interface language of x64dbg Extra (English / Arabic).
// The language follows Options > Languages: "ar*" selects Arabic, anything else English.
// Upstream x64dbg strings use Qt's tr()/.qm translations; the x64dbg Extra features keep
// their texts in a compiled-in dictionary (XLangArEn.inc / XLangEnAr.inc, generated from
// src/gui/Translations/xlang_*.json by src/gui/Translations/generate_xlang.py).
namespace XLang
{
    bool isArabic();
    // "rtl" or "ltr", for HTML dir attributes.
    QString dir();
    // Pick one of two texts written in place.
    QString pick(const QString & english, const QString & arabic);
    // In English mode, turn right-to-left HTML (dir="rtl", direction: rtl, text-align: right)
    // into left-to-right. Arabic mode returns the HTML unchanged.
    QString fixDirection(const QString & html);
}

// Translate a text of the x64dbg Extra features into the interface language.
// Texts without a dictionary entry are returned unchanged.
QString xtr(const QString & text);
QString xtr(const char* utf8);
