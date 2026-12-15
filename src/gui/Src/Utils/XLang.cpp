#include "XLang.h"

#include <QHash>

extern char gCurrentLocale[];

namespace
{
    struct TextPair
    {
        const char* source;
        const char* translation;
    };

    const TextPair kArabicToEnglish[] =
    {
#include "XLangArEn.inc"
        { nullptr, nullptr }
    };

    const TextPair kEnglishToArabic[] =
    {
#include "XLangEnAr.inc"
        { nullptr, nullptr }
    };

    QHash<QString, QString> buildTable(const TextPair* pairs)
    {
        QHash<QString, QString> table;
        for(; pairs->source; ++pairs)
            table.insert(QString::fromUtf8(pairs->source), QString::fromUtf8(pairs->translation));
        return table;
    }
}

namespace XLang
{
    bool isArabic()
    {
        static const bool arabic = QString::fromUtf8(gCurrentLocale).startsWith(QStringLiteral("ar"), Qt::CaseInsensitive);
        return arabic;
    }

    QString dir()
    {
        return isArabic() ? QStringLiteral("rtl") : QStringLiteral("ltr");
    }

    QString pick(const QString & english, const QString & arabic)
    {
        return isArabic() ? arabic : english;
    }

    QString fixDirection(const QString & html)
    {
        if(isArabic())
            return html;
        QString result = html;
        result.replace(QStringLiteral("dir=\"rtl\""), QStringLiteral("dir=\"ltr\""));
        result.replace(QStringLiteral("direction: rtl"), QStringLiteral("direction: ltr"));
        result.replace(QStringLiteral("direction:rtl"), QStringLiteral("direction:ltr"));
        result.replace(QStringLiteral("text-align: right"), QStringLiteral("text-align: left"));
        result.replace(QStringLiteral("text-align:right"), QStringLiteral("text-align:left"));
        result.replace(QStringLiteral("align=\"right\""), QStringLiteral("align=\"left\""));
        return result;
    }
}

QString xtr(const QString & text)
{
    if(text.isEmpty())
        return text;
    static const QHash<QString, QString> arabicToEnglish = buildTable(kArabicToEnglish);
    static const QHash<QString, QString> englishToArabic = buildTable(kEnglishToArabic);
    const QHash<QString, QString> & table = XLang::isArabic() ? englishToArabic : arabicToEnglish;
    const auto found = table.constFind(text);
    return found == table.constEnd() ? text : found.value();
}

QString xtr(const char* utf8)
{
    return xtr(QString::fromUtf8(utf8));
}
