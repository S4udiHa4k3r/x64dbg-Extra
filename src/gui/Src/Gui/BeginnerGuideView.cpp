#include "BeginnerGuideView.h"
#include "XLang.h"

#include "Bridge.h"
#include "StringUtil.h"
#include "Configuration.h"
#include "GuideTheme.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QHash>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPalette>
#include <QToolButton>
#include <QResizeEvent>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QImage>
#include <QPixmap>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollBar>
#include <QStringList>
#include <QTabWidget>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <QVector>

#include <algorithm>
#include <cmath>

namespace
{
    using namespace GuideTheme;
    QString htmlEscape(const QString & text)
    {
        return text.toHtmlEscaped();
    }

    QString codeText(const QString & text)
    {
        return QStringLiteral("<span class=\"code\" dir=\"ltr\">%1</span>").arg(htmlEscape(text));
    }

    QString breakText(const QString & text)
    {
        return htmlEscape(text).replace(QStringLiteral("\n"), QStringLiteral("<br>"));
    }

    QString joinNonEmpty(const QStringList & parts, const QString & separator)
    {
        QStringList filtered;
        for(const auto & part : parts)
        {
            if(!part.trimmed().isEmpty())
                filtered << part;
        }
        return filtered.join(separator);
    }

    QString moduleNameAt(duint address)
    {
        if(address == 0)
            return QString();
        char module[MAX_MODULE_SIZE] = "";
        if(DbgFunctions()->ModNameFromAddr(address, module, true))
            return QString::fromUtf8(module);
        return QString();
    }

    QString labelAt(duint address)
    {
        if(address == 0)
            return QString();
        char label[MAX_LABEL_SIZE] = "";
        if(DbgGetLabelAt(address, SEG_DEFAULT, label))
            return QString::fromUtf8(label);
        return QString();
    }

    QString commentAt(duint address)
    {
        if(address == 0)
            return QString();
        char comment[MAX_COMMENT_SIZE] = "";
        if(DbgGetCommentAt(address, comment))
            return QString::fromUtf8(comment);
        return QString();
    }

    QString describeAddress(duint address)
    {
        if(address == 0)
            return QStringLiteral("0");
        QString result = ToPtrString(address);
        QString label = labelAt(address);
        QString module = moduleNameAt(address);
        if(!label.isEmpty())
            result += QStringLiteral("  (%1)").arg(label);
        else if(!module.isEmpty())
        {
            duint base = DbgFunctions()->ModBaseFromAddr(address);
            result += QStringLiteral("  (%1+0x%2)").arg(module, QString::number(address - base, 16).toUpper());
        }
        return result;
    }

    QString readAsciiString(duint address, int maxLength)
    {
        if(address == 0 || !DbgMemIsValidReadPtr(address))
            return QString();
        QByteArray buffer(maxLength + 1, '\0');
        if(!DbgMemRead(address, buffer.data(), maxLength))
            return QString();
        buffer[maxLength] = '\0';
        int length = 0;
        while(length < maxLength && buffer[length] != '\0')
        {
            auto ch = static_cast<unsigned char>(buffer[length]);
            if((ch < 0x20 && ch != '\t' && ch != '\r' && ch != '\n') || ch == 0x7F)
                return QString();
            length++;
        }
        if(length < 2)
            return QString();
        return QString::fromLatin1(buffer.constData(), length);
    }

    QString readWideString(duint address, int maxLength)
    {
        if(address == 0 || !DbgMemIsValidReadPtr(address))
            return QString();
        QVector<unsigned short> buffer(maxLength + 1, 0);
        if(!DbgMemRead(address, buffer.data(), maxLength * sizeof(unsigned short)))
            return QString();
        buffer[maxLength] = 0;
        int length = 0;
        while(length < maxLength && buffer[length] != 0)
        {
            ushort ch = buffer[length];
            if((ch < 0x20 && ch != '\t' && ch != '\r' && ch != '\n') || ch == 0x7F || ch == 0xFFFE || ch == 0xFFFF)
                return QString();
            length++;
        }
        if(length < 2)
            return QString();
        return QString::fromUtf16(buffer.constData(), length);
    }

    QString readableStringAt(duint address)
    {
        QString wide = readWideString(address, 120);
        if(!wide.isEmpty())
            return wide;
        return readAsciiString(address, 160);
    }

    QString instructionBytes(duint address, int size)
    {
        if(address == 0 || size <= 0 || size > 32)
            return QString();
        QByteArray bytes(size, '\0');
        if(!DbgMemRead(address, bytes.data(), size))
            return QString();
        return QString::fromLatin1(bytes.toHex(' ')).toUpper();
    }

    struct MnemonicReference
    {
        QHash<QString, QString> fullDescriptions;
        QHash<QString, QString> briefDescriptions;
        bool loaded = false;
    };

    MnemonicReference & mnemonicReference()
    {
        static MnemonicReference reference;
        static bool loadAttempted = false;
        if(loadAttempted)
            return reference;
        loadAttempted = true;

        QStringList candidates;
        const QString appDir = QCoreApplication::applicationDirPath();
        candidates << appDir + QStringLiteral("/mnemdb.json");
        candidates << QDir::cleanPath(appDir + QStringLiteral("/../mnemdb.json"));
        candidates << QDir::cleanPath(appDir + QStringLiteral("/../../mnemdb.json"));
        candidates << QDir::currentPath() + QStringLiteral("/bin/mnemdb.json");
        candidates << QDir::currentPath() + QStringLiteral("/mnemdb.json");

        for(const auto & candidate : candidates)
        {
            QFile file(candidate);
            if(!file.exists() || !file.open(QIODevice::ReadOnly))
                continue;
            QJsonParseError error;
            auto document = QJsonDocument::fromJson(file.readAll(), &error);
            if(error.error != QJsonParseError::NoError || !document.isObject())
                continue;

            auto root = document.object();

            auto loadArray = [](const QJsonValue & value, QHash<QString, QString> & destination, bool uppercase)
            {
                if(!value.isArray())
                    return;
                const auto array = value.toArray();
                for(const auto & entry : array)
                {
                    if(!entry.isObject())
                        continue;
                    auto object = entry.toObject();
                    QString mnemonic = object.value(QStringLiteral("mnem")).toString();
                    QString description = object.value(QStringLiteral("description")).toString();
                    if(mnemonic.isEmpty() || description.isEmpty())
                        continue;
                    if(uppercase)
                        mnemonic = mnemonic.toUpper();
                    else
                        mnemonic = mnemonic.toLower();
                    destination.insert(mnemonic, description);
                }
            };

            loadArray(root.value(QStringLiteral("x86-64")), reference.fullDescriptions, true);
            loadArray(root.value(QStringLiteral("x86-64-brief")), reference.briefDescriptions, false);
            reference.loaded = !reference.fullDescriptions.isEmpty() || !reference.briefDescriptions.isEmpty();
            break;
        }
        return reference;
    }

    QString technicalDescription(const QString & mnemonic, int maxLength)
    {
        auto & reference = mnemonicReference();
        if(!reference.loaded)
            return QString();
        QString description = reference.fullDescriptions.value(mnemonic.toUpper());
        if(description.isEmpty())
            return QString();
        description.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
        if(description.size() > maxLength)
            description = description.left(maxLength) + xtr(QStringLiteral("\n... (تم اختصار المرجع، الملف الكامل: bin/mnemdb.json)"));
        return description;
    }

    QString briefDescription(const QString & mnemonic)
    {
        auto & reference = mnemonicReference();
        if(!reference.loaded)
            return QString();
        return reference.briefDescriptions.value(mnemonic.toLower());
    }

    // ---------------------------------------------------------------------------
    // Theme-aware styling (S4udiRoot): every color of the guide is derived from
    // the active x64dbg theme, so the guide matches Dark, Default (light) and all
    // custom themes. The page builders below emit simple HTML; themeGuideHtml()
    // turns it into the final modern layout (accent-striped cards, clean tables).
    // ---------------------------------------------------------------------------
    QString css(const QColor & color)
    {
        return color.name();
    }

    QString pageStyle()
    {
        const GuidePalette p = guidePalette();
        return QStringLiteral(
                   "<style>"
                   "body { font-family: 'Segoe UI', 'Tahoma', sans-serif; font-size: 10pt; color: %1; background-color: %2; }"
                   "a { color: %3; }"
                   ".rtl { direction: rtl; text-align: right; }"
                   ".hero { color: %1; }"
                   ".hero h1 { margin: 0 0 6px 0; font-size: 19pt; font-weight: 600; color: %1; }"
                   ".hero p { margin: 3px 0; color: %4; }"
                   ".credit { color: %3; font-weight: bold; font-size: 9pt; }"
                   "h2 { color: %3; font-size: 13pt; font-weight: 600; margin: 0 0 8px 0; }"
                   "h3 { color: %5; font-size: 11pt; font-weight: 600; margin: 12px 0 4px 0; }"
                   "p { margin: 4px 0 6px 0; }"
                   "li { margin-bottom: 4px; }"
                   "ul, ol { margin: 4px 0 4px 0; }"
                   ".muted { color: %4; }"
                   ".code { font-family: 'Consolas', 'Courier New', monospace; background-color: %6; color: %5; }"
                   ".value { font-family: 'Consolas', 'Courier New', monospace; color: %7; font-weight: bold; }"
                   "table.grid { border-collapse: collapse; margin-top: 6px; }"
                   "table.grid th { background-color: %6; color: %3; font-weight: 600; padding: 7px 10px; border: 1px solid %8; }"
                   "table.grid td { padding: 7px 10px; border: 1px solid %8; vertical-align: top; }"
                   "pre { font-family: 'Consolas', 'Courier New', monospace; font-size: 9pt; background-color: %2; color: %1; "
                   "border: 1px solid %8; padding: 10px; }"
                   "</style>")
               .arg(css(p.fg), css(p.bg), css(p.accent), css(p.muted), css(p.accent2), css(p.card2), css(p.good), css(p.border));
    }

    QString cardOpen(const QColor & stripe, const QColor & background, const QColor & text)
    {
        return QStringLiteral("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\" border=\"0\" "
                              "style=\"margin-top: 12px; background-color: %2;\"><tr>"
                              "<td width=\"5\" style=\"background-color: %1; padding: 0;\"></td>"
                              "<td style=\"padding: 14px 18px; background-color: %2; color: %3;\">")
               .arg(css(stripe), css(background), css(text));
    }

    QString themeGuideHtml(const QString & source)
    {
        const GuidePalette p = guidePalette();
        QString html = source;

        // 1) Theme stylesheet
        static const QRegularExpression styleBlock(QStringLiteral("<style>.*?</style>"),
                QRegularExpression::DotMatchesEverythingOption);
        html.replace(styleBlock, pageStyle());

        // 2) Hero banner: tinted with the theme accent, with an accent stripe
        static const QRegularExpression heroOpen(QStringLiteral("<table[^>]*bgcolor=\"#24101e\"[^>]*>\\s*<tr><td class=\"hero\">"));
        html.replace(heroOpen, QStringLiteral("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\" border=\"0\" "
                                              "style=\"background-color: %1;\"><tr>"
                                              "<td width=\"6\" style=\"background-color: %2; padding: 0;\"></td>"
                                              "<td class=\"hero\" style=\"padding: 18px 22px;\">")
                     .arg(css(p.hero), css(p.accent)));

        // 3) Data tables: full width, clean grid
        html.replace(QStringLiteral("<table>"),
                     QStringLiteral("<table class=\"grid\" width=\"100%\" cellspacing=\"0\" cellpadding=\"0\">"));

        // 4) Cards: <div class="card [warn|ok|muted]"> ... </div> -> accent-striped card tables
        static const QRegularExpression cardStart(QStringLiteral("<div class=\"card([^\"]*)\">"));
        static const QRegularExpression divTag(QStringLiteral("<div\\b|</div>"));
        int searchFrom = 0;
        while(true)
        {
            const auto match = cardStart.match(html, searchFrom);
            if(!match.hasMatch())
                break;
            const int openStart = match.capturedStart();
            const int bodyStart = match.capturedEnd();
            int depth = 1;
            int position = bodyStart;
            int closeStart = -1;
            while(depth > 0)
            {
                const auto tag = divTag.match(html, position);
                if(!tag.hasMatch())
                    break;
                if(tag.captured(0) == QLatin1String("</div>"))
                    depth--;
                else
                    depth++;
                if(depth == 0)
                    closeStart = tag.capturedStart();
                position = tag.capturedEnd();
            }
            if(closeStart < 0)
                break;

            const QString variant = match.captured(1);
            QColor stripe = p.accent;
            QColor background = p.card;
            QColor text = p.fg;
            if(variant.contains(QLatin1String("warn")))
            {
                stripe = p.warn;
                background = p.warnBg;
            }
            else if(variant.contains(QLatin1String("ok")))
            {
                stripe = p.good;
                background = p.okBg;
            }
            else if(variant.contains(QLatin1String("muted")))
            {
                stripe = p.border;
                text = p.muted;
            }

            const QString body = html.mid(bodyStart, closeStart - bodyStart);
            const QString replacement = cardOpen(stripe, background, text) + body + QStringLiteral("</td></tr></table>");
            html.replace(openStart, closeStart + 6 - openStart, replacement);
            searchFrom = openStart + replacement.size();
        }
        return html;
    }

    void setGuideHtml(QTextBrowser* browser, const QString & html)
    {
        browser->setHtml(XLang::fixDirection(themeGuideHtml(html)));
    }

    QString browserStyleSheet()
    {
        const GuidePalette p = guidePalette();
        return QStringLiteral("QTextBrowser { background-color: %1; color: %2; border: none; "
                              "selection-background-color: %3; selection-color: %1; }")
               .arg(css(p.bg), css(p.fg), css(p.accent));
    }

    // Decorative mascot shown in its own side column next to the guide (never on top
    // of text). The glow behind it is tinted with the active theme's accent colors.
    // Replace bin/mascot/mascot.png (transparent PNG) to use another picture.
    class GuideMascot : public QWidget
    {
    public:
        GuideMascot(const QPixmap & pixmap, QWidget* parent)
            : QWidget(parent), mSource(pixmap)
        {
            setAttribute(Qt::WA_TransparentForMouseEvents);
            setFixedWidth(270);
        }

    protected:
        void resizeEvent(QResizeEvent* event) override
        {
            QWidget::resizeEvent(event);
            const int maxWidth = width() - 8;
            const int maxHeight = int(height() * 0.85);
            mScaled = mSource.scaled(maxWidth, maxHeight, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }

        void paintEvent(QPaintEvent*) override
        {
            const GuidePalette p = guidePalette();
            QPainter painter(this);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setRenderHint(QPainter::SmoothPixmapTransform);
            painter.fillRect(rect(), p.bg);

            const int w = width();
            const int h = height();
            const QPoint imageTopLeft((w - mScaled.width()) / 2, h - mScaled.height());
            const QPointF center(w / 2.0, imageTopLeft.y() + mScaled.height() * 0.42);

            // Soft two-tone aurora glow in the theme colors
            auto glow = [&](const QColor & color, const QPointF & at, double radius, int alpha)
            {
                QColor inner = color;
                inner.setAlpha(alpha);
                QColor outer = color;
                outer.setAlpha(0);
                QRadialGradient gradient(at, radius);
                gradient.setColorAt(0.0, inner);
                gradient.setColorAt(1.0, outer);
                painter.fillRect(rect(), gradient);
            };
            glow(p.accent, center, w * 1.05, p.dark ? 95 : 60);
            glow(p.accent2, center + QPointF(-w * 0.2, -mScaled.height() * 0.25), w * 0.7, p.dark ? 60 : 40);

            painter.drawPixmap(imageTopLeft, mScaled);

            // Fade the cut-off bottom edge into the background
            QColor clear = p.bg;
            clear.setAlpha(0);
            QLinearGradient fade(0, h - 40, 0, h);
            fade.setColorAt(0.0, clear);
            fade.setColorAt(1.0, p.bg);
            painter.fillRect(QRect(0, h - 40, w, 40), fade);

            // Thin divider toward the guide content
            QLinearGradient line(0, 0, 0, h);
            QColor lineColor = p.border;
            lineColor.setAlpha(0);
            line.setColorAt(0.0, lineColor);
            lineColor.setAlpha(255);
            line.setColorAt(0.5, lineColor);
            lineColor.setAlpha(0);
            line.setColorAt(1.0, lineColor);
            painter.fillRect(QRect(w - 1, 0, 1, h), line);
        }

    private:
        QPixmap mSource;
        QPixmap mScaled;
    };


    const int kMascotMinGuideWidth = 900;
}

BeginnerGuideView::BeginnerGuideView(QWidget* parent)
    : QWidget(parent)
{
    setupUi();

    connect(Bridge::getBridge(), SIGNAL(updateRegisters()), this, SLOT(refresh()));
    connect(Bridge::getBridge(), SIGNAL(dbgStateChanged(DBGSTATE)), this, SLOT(debugStateChangedSlot(DBGSTATE)));
    connect(Config(), SIGNAL(colorsUpdated()), this, SLOT(applyTheme()));

    setGuideHtml(mExplain, buildWelcomeHtml());
    mExplain->verticalScrollBar()->setValue(0);
}

BeginnerGuideView::~BeginnerGuideView() = default;

void BeginnerGuideView::setupUi()
{
    setObjectName(QStringLiteral("BeginnerGuideView"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    mTabs = new QTabWidget(this);
    mTabs->setDocumentMode(true);

    mExplain = new QTextBrowser(mTabs);
    mExplain->setOpenExternalLinks(true);
    mExplain->setObjectName(QStringLiteral("beginnerExplainBrowser"));

    mBasics = new QTextBrowser(mTabs);
    mBasics->setOpenExternalLinks(true);
    mBasics->setObjectName(QStringLiteral("beginnerBasicsBrowser"));

    mExplain->setStyleSheet(browserStyleSheet());
    mBasics->setStyleSheet(browserStyleSheet());

    mTabs->addTab(mExplain, xtr(QStringLiteral("شرح التعليمة الحالية")));
    mTabs->addTab(mBasics, xtr(QStringLiteral("تعلّم الأساسيات")));

    // Side column with the mascot (left = end side of the RTL text, so it never covers content)
    auto* row = new QHBoxLayout();
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);
    const QPixmap mascotPixmap = loadMascot();
    if(!mascotPixmap.isNull())
    {
        mMascot = new GuideMascot(mascotPixmap, this);
        row->addWidget(mMascot);

        duint enabled = 1;
        if(BridgeSettingGetUint("Gui", "BeginnerGuideMascot", &enabled))
            mMascotEnabled = enabled != 0;

        mMascotToggle = new QToolButton(mTabs);
        mMascotToggle->setCheckable(true);
        mMascotToggle->setChecked(mMascotEnabled);
        mMascotToggle->setAutoRaise(true);
        mMascotToggle->setText(QStringLiteral("✦"));
        mMascotToggle->setToolTip(xtr(QStringLiteral("إظهار/إخفاء الصورة الجانبية")));
        mTabs->setCornerWidget(mMascotToggle, Qt::TopRightCorner);
        connect(mMascotToggle, &QToolButton::toggled, this, [this](bool on)
        {
            mMascotEnabled = on;
            BridgeSettingSetUint("Gui", "BeginnerGuideMascot", on ? 1 : 0);
            updateMascotVisibility();
        });
    }
    row->addWidget(mTabs, 1);
    layout->addLayout(row);
    updateMascotVisibility();

    connect(mTabs, &QTabWidget::currentChanged, this, [this](int index)
    {
        if(index == 1)
        {
            if(!mBasicsReady)
            {
                setGuideHtml(mBasics, buildBasicsHtml());
                mBasics->verticalScrollBar()->setValue(0);
                mBasicsReady = true;
            }
        }
        else
        {
            updateExplanation();
        }
    });
}

void BeginnerGuideView::updateMascotVisibility()
{
    if(mMascot)
        mMascot->setVisible(mMascotEnabled && width() >= kMascotMinGuideWidth);
}

void BeginnerGuideView::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    updateMascotVisibility();
}

void BeginnerGuideView::applyTheme()
{
    if(mMascot)
        mMascot->update();
    mExplain->setStyleSheet(browserStyleSheet());
    mBasics->setStyleSheet(browserStyleSheet());
    mBasicsReady = false;
    if(mTabs->currentIndex() == 1)
    {
        const int scroll = mBasics->verticalScrollBar()->value();
        setGuideHtml(mBasics, buildBasicsHtml());
        mBasics->verticalScrollBar()->setValue(scroll);
    }
    else if(DbgIsDebugging() && mAddress != 0)
        updateExplanation();
    else
        setGuideHtml(mExplain, buildWelcomeHtml());
}

void BeginnerGuideView::setAddress(duint va)
{
    if(va == 0 || va == mAddress)
        return;
    mAddress = va;
    updateExplanation();
}

void BeginnerGuideView::refresh()
{
    if(!DbgIsDebugging())
    {
        if(mAddress != 0)
        {
            mAddress = 0;
            if(mTabs->currentIndex() == 0)
            {
                setGuideHtml(mExplain, buildWelcomeHtml());
                mExplain->verticalScrollBar()->setValue(0);
            }
        }
        return;
    }
    if(mTabs->currentIndex() == 0)
        updateExplanation();
}

void BeginnerGuideView::debugStateChangedSlot(DBGSTATE state)
{
    if(state == paused)
    {
        if(mAddress == 0)
            mAddress = DbgValFromString("cip");
        if(mTabs->currentIndex() == 0)
            updateExplanation();
    }
    else if(state == stopped || state == initialized)
    {
        mAddress = 0;
        if(mTabs->currentIndex() == 0)
        {
            setGuideHtml(mExplain, buildWelcomeHtml());
            mExplain->verticalScrollBar()->setValue(0);
        }
    }
}

void BeginnerGuideView::explainCurrentInstruction()
{
    mTabs->setCurrentWidget(mExplain);
    if(!DbgIsDebugging())
    {
        setGuideHtml(mExplain, buildWelcomeHtml(xtr(QStringLiteral("شغّل برنامجًا أولًا (F9) ثم أوقفه (F12) حتى أستطيع شرح التعليمة الحالية."))));
        mExplain->verticalScrollBar()->setValue(0);
        return;
    }
    if(mAddress == 0)
        mAddress = DbgValFromString("cip");
    updateExplanation();
}

void BeginnerGuideView::showBasics()
{
    if(!mBasicsReady)
    {
        setGuideHtml(mBasics, buildBasicsHtml());
        mBasics->verticalScrollBar()->setValue(0);
        mBasicsReady = true;
    }
    mTabs->setCurrentWidget(mBasics);
}

QString BeginnerGuideView::buildWelcomeHtml(const QString & notice) const
{
    QString html;
    html += QStringLiteral("<!DOCTYPE html><html><head><meta charset=\"utf-8\">");
    html += pageStyle();
    html += QStringLiteral("</head><body><div class=\"rtl\">");

    html += xtr(QStringLiteral(
                    "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"14\" bgcolor=\"#24101e\" style=\"background-color:#24101e;\">"
                    "<tr><td class=\"hero\">"
                    "<h1>دليل المبتدئين في لغة التجميع</h1>"
                    "<p>هذه الصفحة تشرح لك — خطوة بخطوة وبالعربية — ماذا تفعل كل تعليمة يرسمها x64dbg، "
                    "وما معنى القيم والأعلام والمكدس أمامك.</p>"
                    "<p class=\"credit\">إضافة Beginner Guide من تصميم وتطوير S4udiRoot بمشاركة S4udiHacker</p>"
                    "</td></tr></table>"));

    if(!notice.isEmpty())
    {
        html += xtr(QStringLiteral("<div class=\"card warn\"><b>تنبيه:</b> %1</div>")).arg(htmlEscape(notice));
    }

    html += xtr(QStringLiteral(
                    "<div class=\"card\">"
                    "<h2>كيف تستخدم الدليل؟</h2>"
                    "<ol>"
                    "<li>افتح ملفًا من قائمة <b>File &gt; Open</b> ثم اضغط <b>F9</b> لتشغيله.</li>"
                    "<li>أوقف التنفيذ في أي لحظة بالزر <b>F12</b> أو ضع نقطة توقف <b>F2</b> على سطر تريد دراسته.</li>"
                    "<li>اختر أي تعليمة في نافذة <b>Disassembly</b> أو <b>Graph</b>؛ سيتحدث هذا التبويب تلقائيًا ويشرحها لك.</li>"
                    "<li>يمكنك أيضًا الضغط بزر الفأرة الأيمن على التعليمة واختيار "
                    "<span class=\"code\">Explain for beginners (S4udiRoot)</span>.</li>"
                    "<li>للوصول السريع إلى هذا التبويب من أي مكان: <b>Ctrl+Shift+H</b>، أو من قائمة <b>View &gt; Beginner Guide</b>.</li>"
                    "</ol>"
                    "</div>"));

    html += xtr(QStringLiteral(
                    "<div class=\"card\">"
                    "<h2>ماذا يشرح لك كل جزء من الصفحة؟</h2>"
                    "<table>"
                    "<tr><th>القسم</th><th>ماذا تجد فيه؟</th></tr>"
                    "<tr><td><b>معنى التعليمة</b></td><td>شرح عربي مبسط لما تفعله التعليمة، ولماذا تُستخدم في البرامج الحقيقية.</td></tr>"
                    "<tr><td><b>المعاملات والقيم</b></td><td>كل معامل: هل هو قيمة ثابتة أم عنوان ذاكرة؟ وما قيمته الحالية؟ وإلى أين يشير؟</td></tr>"
                    "<tr><td><b>الأعلام (Flags)</b></td><td>حالة CF وZF وSF وOF وغيرها، ولماذا تهم هذه الأعلام في القفزات الشرطية.</td></tr>"
                    "<tr><td><b>المكدس (Stack)</b></td><td>آخر القيم على المكدس، وما تعنيه من حيث المتغيرات المحلية وعنوان الرجوع.</td></tr>"
                    "<tr><td><b>دوال Windows API</b></td><td>إذا كانت التعليمة استدعاءً لدالة معروفة مثل CreateFileW أو MessageBoxA، يعرض لك معناها ومعاملاتها وقيمها.</td></tr>"
                    "<tr><td><b>المرجع التقني</b></td><td>مقتطف إنجليزي من مرجع التعليمات الرسمي الموجود في <span class=\"code\">bin/mnemdb.json</span>.</td></tr>"
                    "</table>"
                    "</div>"));

    html += xtr(QStringLiteral(
                    "<div class=\"card\">"
                    "<h2>أهم اختصارات المبتدئ</h2>"
                    "<table>"
                    "<tr><th>الاختصار</th><th>وظيفته</th></tr>"
                    "<tr><td><span class=\"code\">F2</span></td><td>نقطة توقف (Breakpoint) عند السطر المحدد.</td></tr>"
                    "<tr><td><span class=\"code\">F7</span></td><td>خطوة داخل الدالة (Step Into): ينفذ تعليمة واحدة ويدخل الدوال.</td></tr>"
                    "<tr><td><span class=\"code\">F8</span></td><td>خطوة فوق الدالة (Step Over): ينفذ التعليمة كاملة دون الدخول إلى الدوال.</td></tr>"
                    "<tr><td><span class=\"code\">F9</span></td><td>تشغيل البرنامج حتى نقطة التوقف التالية.</td></tr>"
                    "<tr><td><span class=\"code\">F12</span></td><td>إيقاف البرنامج مؤقتًا.</td></tr>"
                    "<tr><td><span class=\"code\">Ctrl+Shift+H</span></td><td>فتح دليل المبتدئين.</td></tr>"
                    "</table>"
                    "</div>"));

    html += xtr(QStringLiteral(
                    "<div class=\"card ok\">"
                    "<h2>نصيحة أمان</h2>"
                    "<p>لا تشغّل ملفات مجهولة المصدر على جهازك الشخصي. استخدم جهازًا افتراضيًا (Virtual Machine) "
                    "وأخذ لقطة (Snapshot) قبل التشغيل. أنت الآن تتعلم، والأمان أهم من الوصول السريع إلى النتيجة.</p>"
                    "<p>انتقل إلى تبويب <b>تعلّم الأساسيات</b> إذا كنت لا تعرف بعد معنى المسجلات أو المكدس أو الأعلام؛ "
                    "فهناك شرح كامل مبسط يبدأ من الصفر.</p>"
                    "</div>"));

    html += xtr(QStringLiteral(
                    "<div class=\"card muted\">"
                    "<p>هذه الميزة جزء من تعديلات <b>S4udiRoot</b> و<b>S4udiHacker</b> على مشروع x64dbg مفتوح المصدر. "
                    "الشرح العربي من إعداد S4udiRoot، بينما المراجع التقنية مأخوذة من ملفات المشروع الأصلية.</p>"
                    "</div>"));

    html += QStringLiteral("</div></body></html>");
    return html;
}

namespace
{
    QString sectionCard(const QString & title, const QString & body)
    {
        return QStringLiteral("<div class=\"card\"><h2>%1</h2>%2</div>").arg(htmlEscape(title), body);
    }

    QString memorySizeName(MEMORY_SIZE size)
    {
        switch(size)
        {
        case size_byte:
            return xtr(QStringLiteral("بايت (8-بت)"));
        case size_word:
            return xtr(QStringLiteral("كلمة (16-بت)"));
        case size_dword:
            return xtr(QStringLiteral("دبل وورد (32-بت)"));
        case size_qword:
            return xtr(QStringLiteral("كواد وورد (64-بت)"));
        case size_xmmword:
            return xtr(QStringLiteral("128-بت (XMM)"));
        case size_ymmword:
            return xtr(QStringLiteral("256-بت (YMM)"));
        case size_zmmword:
            return xtr(QStringLiteral("512-بت (ZMM)"));
        default:
            return xtr(QStringLiteral("غير معروف"));
        }
    }

    QString hexAndDecimal(duint value)
    {
        return xtr(QStringLiteral("<span class=\"value\">%1</span> <span class=\"muted\">(النظام العشري: %2)</span>"))
               .arg(ToPtrString(value), QString::number(value));
    }
}

namespace
{
    struct ConditionInfo
    {
        const char* codes;
        const char* arabic;
        const char* condition;
    };

    static const ConditionInfo g_conditions[] =
    {
        { "o", "فائض (Overflow)", "OF = 1" },
        { "no", "لا فائض (No Overflow)", "OF = 0" },
        { "b,c,nae", "أصغر (Below)", "CF = 1" },
        { "ae,nb,nc", "أكبر أو يساوي (Above or Equal)", "CF = 0" },
        { "e,z", "يساوي (Equal / Zero)", "ZF = 1" },
        { "ne,nz", "لا يساوي (Not Equal / Not Zero)", "ZF = 0" },
        { "be,na", "أصغر أو يساوي (Below or Equal)", "CF = 1 أو ZF = 1" },
        { "a,nbe", "أكبر (Above)", "CF = 0 و ZF = 0" },
        { "s", "سالب (Sign)", "SF = 1" },
        { "ns", "غير سالب (Not Sign)", "SF = 0" },
        { "p,pe", "زوجي (Parity Even)", "PF = 1" },
        { "np,po", "فردي (Parity Odd)", "PF = 0" },
        { "l,nge", "أصغر (Less، مقارنة بإشارة)", "SF لا يساوي OF" },
        { "ge,nl", "أكبر أو يساوي (Greater or Equal، بإشارة)", "SF = OF" },
        { "le,ng", "أصغر أو يساوي (Less or Equal، بإشارة)", "ZF = 1 أو SF لا يساوي OF" },
        { "g,nle", "أكبر (Greater، بإشارة)", "ZF = 0 و SF = OF" },
        { "ecxz", "المسجل ECX يساوي صفرًا", "ECX = 0" },
        { "rcxz", "المسجل RCX يساوي صفرًا", "RCX = 0" },
        { "cxz", "المسجل CX يساوي صفرًا", "CX = 0" }
    };

    const ConditionInfo* findCondition(const QString & suffix)
    {
        for(const auto & condition : g_conditions)
        {
            const QStringList codes = QString::fromLatin1(condition.codes).split(QLatin1Char(','));
            if(codes.contains(suffix))
                return &condition;
        }
        return nullptr;
    }

    struct ConditionalMnemonic
    {
        QString prefix;
        const ConditionInfo* condition = nullptr;
    };

    ConditionalMnemonic parseConditionalMnemonic(const QString & mnemonic)
    {
        ConditionalMnemonic result;
        QString suffix;
        if(mnemonic.startsWith(QStringLiteral("set")) && mnemonic.size() > 3)
        {
            result.prefix = QStringLiteral("set");
            suffix = mnemonic.mid(3);
        }
        else if(mnemonic.startsWith(QStringLiteral("cmov")) && mnemonic.size() > 4)
        {
            result.prefix = QStringLiteral("cmov");
            suffix = mnemonic.mid(4);
        }
        else if(mnemonic.startsWith(QLatin1Char('j')) && mnemonic != QStringLiteral("jmp") && mnemonic.size() > 1)
        {
            result.prefix = QStringLiteral("j");
            suffix = mnemonic.mid(1);
        }
        if(!suffix.isEmpty())
            result.condition = findCondition(suffix);
        return result;
    }

    struct RegisterInfo
    {
        const char* name;
        const char* description;
    };

    static const RegisterInfo g_registerHelp[] =
    {
        { "rax", "المركم الرئيسي. تُعاد فيه غالبًا قيمة الدوال (Return Value)، ويُستخدم في العمليات الحسابية." },
        { "eax", "الجزء السفلي 32-بت من RAX. الكتابة فيه تصفّر الجزء الأعلى من RAX تلقائيًا." },
        { "ax", "الجزء السفلي 16-بت من RAX. لا تصفّر بقية البتات." },
        { "al", "أدنى بايت في RAX. يُستخدم كثيرًا في معالجة البايتات والنصوص." },
        { "ah", "البايت الثاني من AX (البتات 8-15)." },
        { "rbx", "مسجل عام، غالبًا يحتفظ بعنوان قاعدة أو قيمة مهمة. من مسجلات callee-saved." },
        { "ebx", "الجزء السفلي 32-بت من RBX." },
        { "bx", "الجزء السفلي 16-بت من RBX." },
        { "bl", "أدنى بايت في RBX." },
        { "rcx", "في Windows x64 هو المعامل الأول لأي دالة. يُستخدم أيضًا كعدّاد في الحلقات." },
        { "ecx", "الجزء السفلي 32-بت من RCX، وعدّاد شائع في تعليمة loop." },
        { "cx", "الجزء السفلي 16-بت من RCX." },
        { "cl", "أدنى بايت في RCX، ويُستخدم في إزاحات المتغيرات (shl/shr)." },
        { "rdx", "في Windows x64 هو المعامل الثاني للدالة. ويُستخدم في القسمة والضرب." },
        { "edx", "الجزء السفلي 32-بت من RDX." },
        { "dx", "الجزء السفلي 16-بت من RDX." },
        { "dl", "أدنى بايت في RDX." },
        { "rsi", "مؤشر المصدر (Source Index) في عمليات النصوص، ومن مسجلات callee-saved." },
        { "esi", "الجزء السفلي 32-بت من RSI." },
        { "rdi", "مؤشر الهدف (Destination Index) في عمليات النصوص، ومن مسجلات callee-saved." },
        { "edi", "الجزء السفلي 32-بت من RDI." },
        { "rbp", "مؤشر الإطار (Base Pointer). يُستخدم للوصول إلى المتغيرات المحلية ومعاملات الدالة." },
        { "ebp", "الجزء السفلي 32-بت من RBP." },
        { "rsp", "مؤشر المكدس (Stack Pointer). يشير دائمًا إلى أعلى قيمة مضافة على المكدس." },
        { "esp", "الجزء السفلي 32-بت من RSP." },
        { "rip", "مؤشر التعليمة (Instruction Pointer): عنوان التعليمة التالية التي سينفذها المعالج." },
        { "eip", "الجزء السفلي 32-بت من RIP في الأنظمة 32-بت." },
        { "r8", "المعامل الثالث للدالة في Windows x64. من مسجلات caller-saved." },
        { "r9", "المعامل الرابع للدالة في Windows x64. من مسجلات caller-saved." },
        { "r10", "مسجل مؤقت caller-saved، يستخدمه النظام غالبًا." },
        { "r11", "مسجل مؤقت caller-saved، يُستخدم أيضًا في syscall." },
        { "r12", "مسجل عام callee-saved: الدالة التي تستدعيها ملزمة بإرجاع قيمته كما كانت." },
        { "r13", "مسجل عام callee-saved." },
        { "r14", "مسجل عام callee-saved." },
        { "r15", "مسجل عام callee-saved." },
        { "eflags", "مسجل الأعلام: يحتوي على نتائج المقارنات وحالة المعالج (ZF, CF, SF, OF...)." },
        { "rflags", "النسخة 64-بت من مسجل الأعلام." },
        { "xmm0", "مسجل SIMD. في Windows x64 يعيد القيم العشرية (float/double) وتُمرر فيه أحيانًا المعاملات العشرية." },
        { "xmm1", "مسجل SIMD للمعاملات العشرية الإضافية." },
        { "xmm2", "مسجل SIMD." },
        { "xmm3", "مسجل SIMD." }
    };

    QString registerDescription(const QString & registerName)
    {
        QString name = registerName.trimmed().toLower();
        name.remove(QStringLiteral("ptr"));
        name = name.trimmed();
        for(const auto & info : g_registerHelp)
        {
            if(name == QString::fromLatin1(info.name))
                return xtr(QString::fromUtf8(info.description));
        }
        if(name.size() == 3 && name.startsWith(QLatin1Char('r')) && name.at(1).isDigit())
        {
            QString base = name.left(2);
            for(const auto & info : g_registerHelp)
            {
                if(base == QString::fromLatin1(info.name))
                    return xtr(QString::fromUtf8(info.description));
            }
        }
        if(name.startsWith(QStringLiteral("xmm")))
            return xtr(QStringLiteral("مسجل SIMD (128-بت) يُستخدم في العمليات المتوازية والأرقام العشرية."));
        if(name.startsWith(QStringLiteral("ymm")))
            return xtr(QStringLiteral("مسجل AVX (256-بت) للعمليات المتجهية."));
        if(name.startsWith(QStringLiteral("zmm")))
            return xtr(QStringLiteral("مسجل AVX-512 (512-بت) للعمليات المتجهية المتقدمة."));
        return QString();
    }

    struct FlagDisplay
    {
        QString name;
        bool value;
        QString meaning;
    };

    QVector<FlagDisplay> flagsFromEflags(duint eflags)
    {
        QVector<FlagDisplay> flags;
        flags.append({ QStringLiteral("CF"), (eflags & (1ULL << 0)) != 0, xtr(QStringLiteral(" Carry: حمل/استلاف في آخر عملية، ويُستخدم للمقارنة بدون إشارة.")) });
        flags.append({ QStringLiteral("PF"), (eflags & (1ULL << 2)) != 0, xtr(QStringLiteral(" Parity: زوجية عدد البتات في أقل بايت من النتيجة.")) });
        flags.append({ QStringLiteral("AF"), (eflags & (1ULL << 4)) != 0, xtr(QStringLiteral(" Auxiliary Carry: حمل من البت الرابع، يهم في عمليات BCD.")) });
        flags.append({ QStringLiteral("ZF"), (eflags & (1ULL << 6)) != 0, xtr(QStringLiteral(" Zero: النتيجة صفر (أو القيمتان متساويتان بعد cmp).")) });
        flags.append({ QStringLiteral("SF"), (eflags & (1ULL << 7)) != 0, xtr(QStringLiteral(" Sign: النتيجة سالبة (البت الأعلى = 1).")) });
        flags.append({ QStringLiteral("TF"), (eflags & (1ULL << 8)) != 0, xtr(QStringLiteral(" Trap: وضع التتبع خطوة بخطوة (يستخدمه المدقق).")) });
        flags.append({ QStringLiteral("IF"), (eflags & (1ULL << 9)) != 0, xtr(QStringLiteral(" Interrupt: السماح بالمقاطعات الخارجية.")) });
        flags.append({ QStringLiteral("DF"), (eflags & (1ULL << 10)) != 0, xtr(QStringLiteral(" Direction: اتجاه عمليات النصوص (0 = للأمام).")) });
        flags.append({ QStringLiteral("OF"), (eflags & (1ULL << 11)) != 0, xtr(QStringLiteral(" Overflow: فائض في العمليات ذات الإشارة.")) });
        return flags;
    }

    QString flagBadge(const FlagDisplay & flag)
    {
        const GuidePalette palette = guidePalette();
        const QString color = flag.value ? css(palette.good) : css(palette.muted);
        const QString background = flag.value ? css(palette.okBg) : css(palette.card2);
        return QStringLiteral("<span style=\"font-family:Consolas,monospace;color:%1;background:%2;padding:2px 6px;border-radius:4px;\"><b>%3</b>=%4</span>")
               .arg(color, background, htmlEscape(flag.name), flag.value ? QStringLiteral("1") : QStringLiteral("0"));
    }

    struct MnemonicInfo
    {
        const char* aliases;
        const char* title;
        const char* meaning;
        const char* effect;
        const char* example;
        const char* tip;
    };

    static const MnemonicInfo g_mnemonicHelp[] =
    {
        {
            "mov",
            "نقل/نسخ قيمة",
            "تنسخ قيمة من المصدر إلى الهدف. المصدر يمكن أن يكون مسجلًا أو قيمة ثابتة أو ذاكرة، والهدف يمكن أن يكون مسجلًا أو ذاكرة. لا تحسب شيئًا ولا تغيّر الأعلام؛ هي مجرد نسخ.",
            "لا تؤثر على الأعلام.",
            "mov eax, 1\nmov [rbp-8], eax\nmov rax, [rcx]",
            "إذا كان الهدف مسجلًا 32-بت مثل EAX فإن المعالج يصفّر تلقائيًا الجزء الأعلى من RAX. أما الكتابة في AL أو AX فلا تصفّر الباقي."
        },
        {
            "lea",
            "حساب عنوان دون قراءة الذاكرة",
            "تحسب عنوانًا فعليًا من تعبير الذاكرة وتضعه في المسجل الهدف، لكنها لا تقرأ القيمة الموجودة في ذلك العنوان. تستخدم غالبًا لجمع المؤشرات وحساب عناوين المتغيرات والنصوص.",
            "لا تؤثر على الأعلام.",
            "lea rax, [rbp-0x20]\nlea rcx, [rip+0x1234]",
            "الفرق بين mov rax, [rbp-8] و lea rax, [rbp-8]: الأولى تقرأ القيمة من الذاكرة، والثانية تضع عنوان الذاكرة نفسه."
        },
        {
            "movzx",
            "نسخ مع توسيع بالأصفار",
            "تنسخ قيمة أصغر (بايت أو كلمة) إلى مسجل أكبر، وتملأ البتات الزائدة بالأصفار. تفيد عند قراءة حقل صغير من الذاكرة أو بايت من نص.",
            "لا تؤثر على الأعلام.",
            "movzx eax, byte ptr [rcx]\nmovzx rdx, word ptr [r8]",
            "استخدمها عندما تريد القيمة كعدد غير سالب. لو كانت القيمة المنسوخة سالبة وأردت الحفاظ على الإشارة فاستخدم movsx."
        },
        {
            "movsx,movsxd",
            "نسخ مع توسيع بالإشارة",
            "تنسخ قيمة أصغر إلى مسجل أكبر مع تكرار بت الإشارة، فتبقى الأعداد السالبة سالبة. movsxd خاصة بتوسيع 32-بت إلى 64-بت.",
            "لا تؤثر على الأعلام.",
            "movsx eax, byte ptr [rcx]\nmovsxd rax, dword ptr [rdx]",
            "لو كان البايت 0xFF فـ movzx يعطيك 255، بينما movsx يعطيك -1. اختيار التعليمتين يعتمد على نوع البيانات."
        },
        {
            "xchg",
            "تبادل قيمتين",
            "تبدل القيمة بين المعاملين. إذا كان أحدهما في الذاكرة فإن المعالج ينفذ قفلًا ضمنيًا (atomic) على مستوى الناقل.",
            "لا تؤثر على الأعلام.",
            "xchg eax, ebx\nxchg [rdi], rsi",
            "تظهر كثيرًا في دوال المزامنة وفي تبديل قيم المتغيرات دون الحاجة إلى مسجل مؤقت."
        },
        {
            "push",
            "دفع قيمة إلى المكدس",
            "تنقص مؤشر المكدس RSP بمقدار حجم المؤشر (8 بايت في x64، 4 في x86) ثم تكتب القيمة في العنوان الجديد. المكدس ينمو نزولًا إلى عناوين أقل.",
            "تغيّر RSP فقط، ولا تغيّر الأعلام.",
            "push rax\npush 0x40\npush qword ptr [rbp-8]",
            "بعد push rax تصبح القيمة على قمة المكدس عند [rsp]. تعليمة pop rax تعيدها وتزيد RSP."
        },
        {
            "pop",
            "سحب قيمة من المكدس",
            "تقرأ القيمة من قمة المكدس [rsp] ثم تزيد RSP بمقدار حجم المؤشر. عكس push تمامًا.",
            "تغيّر RSP فقط، ولا تغيّر الأعلام.",
            "pop rax\npop qword ptr [rbp-8]",
            "يجب أن يكون المكدس متوازنًا: كل push يقابله pop أو تنظيف مناسب، وإلا فسيتلف عنوان الرجوع وتنهار الدالة."
        },
        {
            "pushfq,pushfd,pushf,popfq,popfd,popf",
            "حفظ/استعادة مسجل الأعلام",
            "pushfq تدفع قيمة RFLAGS إلى المكدس، وpopfq تستعيدها منه. تستخدمها بعض الدوال لحفظ الأعلام قبل عمليات حساسة.",
            "pushfq تغيّر RSP؛ popfq تغيّر RSP وكل الأعلام المستعادة.",
            "pushfq\npopfq",
            "رؤية pushfq ثم popfq في دالة غالبًا تعني أنها تحافظ على حالة الأعلام للكود الذي استدعاها."
        },
        {
            "add",
            "جمع",
            "تجمع المصدر إلى الهدف وتخزن الناتج في الهدف: dest = dest + src. تضبط الأعلام حسب الناتج.",
            "تؤثر على CF وPF وAF وZF وSF وOF.",
            "add rax, 0x10\nadd [rbp-8], ecx",
            "بعد add تفحص غالبًا ZF (هل الناتج صفر؟) أو CF (هل حدث حمل؟)."
        },
        {
            "sub",
            "طرح",
            "تطرح المصدر من الهدف وتخزن الناتج في الهدف: dest = dest - src. تضبط الأعلام حسب الناتج.",
            "تؤثر على CF وPF وAF وZF وSF وOF.",
            "sub rsp, 0x20\nsub eax, 1",
            "طرح قيمة من RSP هو الطريقة المعتادة لحجز مساحة للمتغيرات المحلية في بداية الدالة."
        },
        {
            "inc",
            "زيادة بمقدار واحد",
            "تضيف 1 إلى المعامل. تشبه add operand, 1 لكنها لا تغيّر علم الحمل CF.",
            "تؤثر على PF وAF وZF وSF وOF، ولا تؤثر على CF.",
            "inc eax\ninc qword ptr [rbx+8]",
            "تظهر بكثرة في عدّادات الحلقات وفي زيادة المؤشرات."
        },
        {
            "dec",
            "إنقاص بمقدار واحد",
            "تطرح 1 من المعامل. تشبه sub operand, 1 لكنها لا تغيّر علم الحمل CF.",
            "تؤثر على PF وAF وZF وSF وOF، ولا تؤثر على CF.",
            "dec ecx\ndec dword ptr [rbp-4]",
            "غالبًا تسبق قفزة شرطية مثل jnz لتنفيذ حلقة بعدد معروف من المرات."
        },
        {
            "adc",
            "جمع مع الحمل",
            "تجمع المصدر والهدف وقيمة علم الحمل CF: dest = dest + src + CF. تستخدم في جمع الأعداد الكبيرة المقسومة إلى أجزاء.",
            "تؤثر على CF وPF وAF وZF وSF وOF.",
            "adc rax, rdx\nadc rbx, 0",
            "بعد adc صغيرة تأتي عادة adc للجزء الأعلى لنقل الحمل بين الكلمات."
        },
        {
            "sbb",
            "طرح مع الاستلاف",
            "تطرح المصدر وقيمة علم الحمل: dest = dest - src - CF. تستخدم في طرح الأعداد الكبيرة المقسومة إلى أجزاء.",
            "تؤثر على CF وPF وAF وZF وSF وOF.",
            "sbb rax, rdx\nsbb rbx, 0",
            "تظهر في عمليات الضرب والقسمة متعددة الكلمات وفي المقارنات الدقيقة."
        },
        {
            "neg",
            "تغيير الإشارة",
            "تحسب 0 - المعامل وتضع الناتج في نفس المعامل. تكافئ ضرب القيمة في -1 عند التعامل مع الأعداد ذات الإشارة.",
            "تؤثر على CF وPF وAF وZF وSF وOF.",
            "neg eax\nneg qword ptr [rbp-8]",
            "CF يصبح 1 إذا كان المعامل الأصلي غير صفري، لأن العملية أحدثت استلافًا."
        },
        {
            "mul",
            "ضرب بدون إشارة",
            "تضرب RAX (أو AL/AX/EAX حسب حجم المعامل) في المعامل. الناتج الكامل يوضع في RDX:RAX (أو DX:AX). للنسخة 64-بت: RDX:RAX = RAX × operand.",
            "تؤثر على CF وOF (وباقي الأعلام غير معرّفة).",
            "mul rcx\nmul dword ptr [rbp-8]",
            "قبل mul تأكد أن RDX لا يحتوي على بقايا مهمة؛ العملية تكتب فيه الجزء الأعلى من الناتج."
        },
        {
            "imul",
            "ضرب بإشارة",
            "تضرب قيمتين مع اعتبار الإشارة. بصيغة المعامل الواحد: RDX:RAX = RAX × operand. وبصيغة معاملين أو ثلاثة: dest = src1 × src2 مع الاحتفاظ بالجزء السفلي فقط.",
            "تؤثر على CF وOF (وباقي الأعلام غير معرّفة).",
            "imul rax, rcx\nimul eax, edx, 4",
            "الصيغة imul reg, reg, constant شائعة جدًا لحساب فهرس مصفوفة مثل index * sizeof(element)."
        },
        {
            "div",
            "قسمة بدون إشارة",
            "تقسم RDX:RAX على المعامل. الناتج (القسمة) في RAX والباقي في RDX. إذا كان المقسوم عليه صفرًا أو كان الناتج أكبر من حجم المسجل تحدث مقاطعة قسمة.",
            "الأعلام غير معرّفة بعد القسمة.",
            "div rcx\ndiv dword ptr [rbp-8]",
            "قبل div يجب تصفير RDX عادة (xor edx, edx) حتى لا يدخل الجزء الأعلى في عملية القسمة."
        },
        {
            "idiv",
            "قسمة بإشارة",
            "تقسم RDX:RAX على المعامل مع اعتبار الإشارة. الناتج في RAX والباقي في RDX. قبلها يجب توسيع إشارة المقسوم باستخدام cdq أو cqo.",
            "الأعلام غير معرّفة بعد القسمة.",
            "cqo\nidiv rcx",
            "نسيان cqo قبل idiv من أشهر أسباب الانهيار؛ لأن RDX قد يحتوي على قيمة عشوائية."
        },
        {
            "cdq,cqo,cdqe,cwde,cbw",
            "توسيع الإشارة للقسمة",
            "cdq تملأ EDX بإشارة EAX، وcqo تملأ RDX بإشارة RAX، وcdqe توسّع EAX إلى RAX، وcwde/cbw توسّعان إلى 32/16-بت. تستخدم قبل القسمة ذات الإشارة أو لتحويل نوع صغير إلى أكبر.",
            "لا تؤثر على الأعلام.",
            "cdq\nidiv ebx\ncqo\nidiv rcx",
            "إذا رأيت cqo قبل idiv فاعلم أن المبرمج يجهّز RDX:RAX للقسمة 64-بت."
        },
        {
            "and",
            "و المنطقية (AND)",
            "تنفذ AND بتًا ببت بين المصدر والهدف وتخزن الناتج في الهدف. تستخدم لعزل بتات معينة (Mask) أو لاختبارها.",
            "تؤثر على PF وZF وSF، وتصفّر CF وOF، وتترك AF غير معرّف.",
            "and eax, 0xFF\nand rsp, -16",
            "and rsp, -16 من أشهر أسطر محاذاة المكدس في بداية الدوال المُحسّنة."
        },
        {
            "or",
            "أو المنطقية (OR)",
            "تنفذ OR بتًا ببت بين المصدر والهدف. تستخدم لتفعيل بتات معينة دون تغيير الباقي.",
            "تؤثر على PF وZF وSF، وتصفّر CF وOF، وتترك AF غير معرّف.",
            "or eax, 1\nor byte ptr [rcx], 4",
            "or مع قيمة مثل 0x80000000 تُستخدم لتعيين بت الإشارة أو أعلام خيارات."
        },
        {
            "xor",
            "أو الحصرية (XOR)",
            "تنفذ XOR بتًا ببت. إذا كان المعاملان متساويين فالناتج صفر. تستخدم لتصفير المسجلات بسرعة أو لتشفير بسيط.",
            "تؤثر على PF وZF وSF، وتصفّر CF وOF، وتترك AF غير معرّف.",
            "xor eax, eax\nxor byte ptr [rcx], 0x55",
            "xor eax, eax هي الطريقة القياسية لتصفير EAX (وأيضًا RAX)؛ لا تنخدع بها عند تحليل الكود."
        },
        {
            "not",
            "النفي المنطقي (NOT)",
            "تعكس كل بت في المعامل: 0 يصبح 1 و1 يصبح 0. لا تؤثر على أي علم.",
            "لا تؤثر على الأعلام.",
            "not eax\nnot qword ptr [rbp-8]",
            "not ليست سالبًا! لتحويل الإشارة استخدم neg. not تعكس البتات فقط."
        },
        {
            "test",
            "اختبار بتات (AND بدون حفظ)",
            "تنفذ AND بين المعاملين وتضبط الأعلام بناءً على الناتج، لكنها لا تحفظ الناتج. تستخدم قبل القفزات الشرطية لفحص بت معين أو هل القيمة صفر.",
            "تؤثر على PF وZF وSF، وتصفّر CF وOF.",
            "test eax, eax\ntest byte ptr [rcx], 1",
            "test eax, eax ثم jz يعني: إذا كانت EAX صفرًا اقفز. رؤية test مع نفس المسجل شائعة جدًا."
        },
        {
            "cmp",
            "مقارنة",
            "تنفذ طرحًا داخليًا (dest - src) وتضبط الأعلام بناءً على الناتج دون حفظه. هي أساس كل القفزات الشرطية.",
            "تؤثر على CF وPF وAF وZF وSF وOF.",
            "cmp eax, 5\ncmp byte ptr [rcx], 0",
            "بعد cmp تأتي jcc المناسبة: je للمساواة، jl للأصغر بإشارة، jb للأصغر بدون إشارة. انتبه لنوع المقارنة."
        },
        {
            "shl,sal",
            "إزاحة لليسار",
            "تزيح بتات الهدف إلى اليسار بعدد محدد، وتُدخل أصفارًا من اليمين. الإزاحة بمقدار 1 تعادل الضرب في 2.",
            "CF يحمل آخر بت خرج، وOF يتغير عند الإزاحة بمقدار 1، وتتأثر ZF وSF وPF.",
            "shl eax, 2\nshl rdx, cl",
            "shl eax, 2 تعادل ضرب EAX في 4. في x64 يُقنع عدد الإزاحات بـ 6 بتات (0-63)."
        },
        {
            "shr",
            "إزاحة لليمين منطقية",
            "تزيح بتات الهدف إلى اليمين وتُدخل أصفارًا من اليسار. تعادل القسمة على 2 للأعداد غير السالبة.",
            "CF يحمل آخر بت خرج، وOF يتغير عند الإزاحة بمقدار 1، وتتأثر ZF وSF وPF.",
            "shr eax, 1\nshr rdx, cl",
            "shr تختلف عن sar:shr تملأ بالأصفار، لذلك لا تحافظ على إشارة الأعداد السالبة."
        },
        {
            "sar",
            "إزاحة لليمين بإشارة",
            "تزيح بتات الهدف إلى اليمين مع تكرار بت الإشارة (أعلى بت) من اليسار. تحافظ على إشارة العدد، وتعادل القسمة على 2 مع التقريب نحو السالب.",
            "CF يحمل آخر بت خرج، وOF يتغير عند الإزاحة بمقدار 1، وتتأثر ZF وSF وPF.",
            "sar eax, 1\nsar rdx, cl",
            "في الأعداد السالبة: shr لا تساوي القسمة، بينما sar تقارب القسمة على 2. المترجمات تستخدم sar كثيرًا."
        },
        {
            "rol",
            "تدوير لليسار",
            "تدور البتات إلى اليسار؛ البت الذي يخرج من الأعلى يدخل من الأسفل. لا تضيع أي بت.",
            "CF يحمل آخر بت خرج، وOF يتغير عند التدوير بمقدار 1.",
            "rol eax, 8\nrol byte ptr [rcx], 1",
            "التدوير شائع في التشفير وحسابات CRC وفي تبديل ترتيب البايتات."
        },
        {
            "ror",
            "تدوير لليمين",
            "تدور البتات إلى اليمين؛ البت الذي يخرج من الأسفل يدخل من الأعلى. لا تضيع أي بت.",
            "CF يحمل آخر بت خرج، وOF يتغير عند التدوير بمقدار 1.",
            "ror eax, 8\nror rdx, cl",
            "ror مع قيمة 8 أو 16 تستخدم لتبديل ترتيب البايتات في الأعداد."
        },
        {
            "rcl,rcr",
            "تدوير مع الحمل",
            "تدوير عبر علم الحمل CF: البت الخارج من أحد الطرفين يدخل في CF، وقيمة CF القديمة تدخل من الطرف الآخر. تستخدم في حسابات متعددة الكلمات.",
            "CF جزء من التدوير، وOF يتغير عند التدوير بمقدار 1.",
            "rcl eax, 1\nrcr rdx, cl",
            "أقل شيوعًا من rol/ror، لكنها تظهر في الكود القديم وحسابات CRC."
        },
        {
            "bt,bts,btr,btc",
            "اختبار/تعديل بت",
            "bt تختبر بتًا معينًا وتضع قيمته في CF. bts تفعّله، btr تصفّره، btc تعكسه. رقم البت يمكن أن يكون قيمة فورية أو موجودًا في مسجل.",
            "تؤثر على CF فقط.",
            "bt eax, 3\nbts qword ptr [rcx], 7\nbtr edx, 1",
            "تراها كثيرًا في فحص أعلام الخيارات (Flags) داخل هياكل البيانات."
        },
        {
            "bsf,bsr,tzcnt,lzcnt",
            "البحث عن أول بت",
            "bsf تجد أول بت يساوي 1 بدءًا من الأقل، وbsr من الأعلى. tzcnt/lzcnt نسخ أحدث تعدّ الأصفار من الطرفين. النتيجة فهرس البت.",
            "تؤثر على ZF (إذا كان المعامل صفرًا) وبعض الأعلام الأخرى حسب المعالج.",
            "bsf eax, ecx\nbsr rdx, r8\ntzcnt eax, ecx",
            "تستخدم في خوارزميات الضغط والتشفير وفي تحديد أعلى بت في رقم."
        },
        {
            "popcnt",
            "عدّ البتات المشتعلة",
            "تعد عدد البتات التي قيمتها 1 في المعامل وتضع العدد في الهدف. تحتاج دعم المعالج (POPCNT).",
            "تؤثر على ZF وPF وCF وOF (OF وSF وAF تصبح صفرًا).",
            "popcnt eax, ecx\npopcnt rax, [rbp-8]",
            "تظهر في حسابات Hamming Weight وفي كشف بعض أنواع التشفير."
        },
        {
            "shld,shrd",
            "إزاحة مزدوجة",
            "shld تُزحف بتات الهدف لليسار وتُدخل بتات من مسجل آخر من اليمين. shrd تفعل العكس. تستخدم لتحريك أعداد أكبر من حجم المسجل.",
            "CF يحمل آخر بت خرج، وتتأثر ZF وSF وPF، وOF عند الإزاحة بمقدار 1.",
            "shld rax, rdx, 8\nshrd rcx, rbx, 1",
            "تظهر في ضرب/قسمة الأعداد الكبيرة وفي خوارزميات التجزئة."
        },
        {
            "jmp",
            "قفزة غير شرطية",
            "تنقل التنفيذ مباشرة إلى عنوان آخر دون أي شرط. لا تعود تلقائيًا؛ إذا أردت العودة استخدم call. القفزة قد تكون مباشرة إلى عنوان ثابت أو غير مباشرة عبر مسجل/ذاكرة.",
            "لا تؤثر على الأعلام.",
            "jmp 0x401000\njmp rax\njmp qword ptr [rip+0x1234]",
            "jmp qword ptr [rip+...] في بداية دالة مستوردة غالبًا يعني تمريرًا إلى دالة Windows API حقيقية (Import Thunk)."
        },
        {
            "call",
            "استدعاء دالة",
            "تدفع عنوان التعليمة التالية إلى المكدس (عنوان الرجوع) ثم تقفز إلى الدالة. عند انتهاء الدالة تعود تعليمة ret إلى العنوان المحفوظ.",
            "تغيّر RSP (تدفع عنوان الرجوع) ولا تغيّر الأعلام.",
            "call 0x401000\ncall rax\ncall qword ptr [rip+0x1234]",
            "في x64 يجب أن تكون المعاملات الأربعة الأولى في RCX وRDX وR8 وR9، مع حجز 32 بايت مساحة ظل (Shadow Space) على المكدس قبل الاستدعاء."
        },
        {
            "ret,retn,retf",
            "العودة من دالة",
            "تسحب عنوان الرجوع من قمة المكدس وتقفز إليه. retn تعني العودة القريبة، وretf للعودة البعيدة. قد تتبعها قيمة تحرر معاملات المكدس في اصطلاحات 32-بت.",
            "تغيّر RSP وتعيد التنفيذ إلى المتصل.",
            "ret\nret 8",
            "إذا رأيت ret بقيمة مثل ret 8 فهذا يعني أن الدالة تنتمي إلى اصطلاح stdcall في 32-بت وتنظف 8 بايت من المعاملات."
        },
        {
            "leave",
            "إنهاء إطار الدالة",
            "تعيد المكدس إلى حالة ما قبل الدالة: rsp = rbp ثم pop rbp. تكافئ mov rsp, rbp ثم pop rbp. تظهر عادة قبل ret.",
            "تغيّر RSP وRBP.",
            "leave\nret",
            "تسلسل leave ثم ret هو نهاية دالة تقليدية في 32-بت والكود غير المُحسّن في 64-بت."
        },
        {
            "enter",
            "بداية إطار الدالة",
            "تنشئ إطار مكدس جديد: تدفع RBP ثم تجعله يساوي RSP، وقد تحجز مساحة للمتغيرات المحلية. عكس leave. نادرًا ما يستخدمها المترجم الحديث.",
            "تغيّر RSP وRBP.",
            "enter 0x20, 0",
            "إذا رأيتها فاعلم أنها مجرد مقدمة دالة تقليدية؛ يمكنك متابعة القراءة كأنها push rbp ثم mov rbp, rsp ثم sub rsp, 0x20."
        },
        {
            "nop",
            "لا شيء",
            "لا تفعل شيئًا سوى استهلاك دورة أو أكثر. تستخدم للمحاذاة أو كحشو بعد تعديل الكود أو لمنع تنفيذ بايتات معينة.",
            "لا تؤثر على أي شيء.",
            "nop\nnop dword ptr [rax]",
            "تسلسل nop طويل قد يكون محاذاة أو مساحة محجوزة لتعديل الكود لاحقًا."
        },
        {
            "int3",
            "نقطة توقف برمجية",
            "تولّد مقاطعة 3، وهي الطريقة التي يضع بها المدقق نقاط التوقف (البايت 0xCC). عندها يتوقف البرنامج ويسلم التحكم للمدقق.",
            "لا تؤثر على أعلام البرنامج.",
            "int3",
            "إذا وجدت 0xCC في الكود فهذا غالبًا نقطة توقف أضافها x64dbg أو المضاد للتحليل."
        },
        {
            "int",
            "مقاطعة برمجية",
            "تنفذ مقاطعة برمجية برقم محدد. في ويندوز، int 2E كان يستخدم لاستدعاءات النظام القديمة، وint 3 للتوقف.",
            "تغيّر سياق المعالج وقد تعود إلى وضع المستخدم.",
            "int 3\nint 0x2E",
            "معظم برامج ويندوز الحديثة تستخدم syscall بدل int 2E، لكنك قد تراها في كود قديم."
        },
        {
            "syscall,sysenter",
            "استدعاء نظام",
            "تنقل التنفيذ إلى نواة النظام لتنفيذ خدمة. رقم الخدمة يوضع عادة في EAX، والمعاملات في مسجلات محددة. بعدها يعود التنفيذ إلى البرنامج.",
            "تغيّر RCX وR11 (في syscall) وأعلامًا حسب النظام.",
            "syscall",
            "في ويندوز x64 يحمل EAX رقم الخدمة. تعليمة syscall شائعة في البرامج المحمية وفي كود النواة."
        },
        {
            "hlt",
            "إيقاف المعالج",
            "توقف تنفيذ المعالج حتى وصول مقاطعة. تعليمة مميزة للنواة، ولا يُسمح بتنفيذها في وضع المستخدم.",
            "لا تؤثر على أعلام المستخدم.",
            "hlt",
            "ظهورها في برنامج عادي مؤشر على كود نواة أو محاولة اكتشاف بيئة افتراضية."
        },
        {
            "loop,loope,loopne,loopz,loopnz",
            "حلقة بعدّاد",
            "loop تنقص RCX/ECX ثم تقفز إذا لم يصل العدّاد إلى صفر. loope تقفز إذا كان ZF=1 أيضًا، وloopne إذا كان ZF=0. تستخدم لحلقات بسيطة.",
            "لا تغيّر الأعلام؛ تعتمد على ZF في النسخ الشرطية.",
            "loop 0x401010\nloope 0x401020",
            "المترجمات الحديثة تفضل dec ثم jnz، لكن loop تظهر في الكود المكتوب بلغة التجميع يدويًا."
        },
        {
            "cmpxchg",
            "مقارنة وتبديل ذرّية",
            "تقارن قيمة الهدف مع المسجل التراكمي (AL/AX/EAX/RAX). إذا تساوتا يُكتب المصدر في الهدف، وإلا تُحمّل قيمة الهدف في المركم. مع lock تصبح ذرّية.",
            "تؤثر على ZF (تساوي أم لا) وباقي أعلام الطرح.",
            "lock cmpxchg [rcx], rdx",
            "أساس تنفيذ الأقفال (Mutex) والعمليات الذرّية في البرامج متعددة الخيوط."
        },
        {
            "xadd",
            "تبديل وجمع ذرّي",
            "تبدل قيمة المصدر والهدف ثم تجمع القيمتين وتضع الناتج في الهدف. مع lock تستخدم في العدّادات الذرّية.",
            "تؤثر على أعلام الجمع.",
            "lock xadd [rcx], eax",
            "تظهر في دوال زيادة/إنقاص المراجع (Reference Counting)."
        },
        {
            "bswap",
            "عكس ترتيب البايتات",
            "تعكس ترتيب بايتات المسجل. تحول بين Little Endian وBig Endian. مهمة عند قراءة قيم من الشبكة أو ملفات بصيغة معينة.",
            "لا تؤثر على الأعلام.",
            "bswap eax\nbswap rdx",
            "إذا رأيت bswap قبل أو بعد قراءة من socket فغالبًا يتم تحويل ترتيب البايتات (Network Byte Order)."
        },
        {
            "movs,movsb,movsw,movsd,movsq,stos,stosb,stosw,stosd,stosq,lods,lodsb,lodsw,lodsd,lodsq,cmps,cmpsb,cmpsw,cmpsd,cmpsq,scas,scasb,scasw,scasd,scasq",
            "عمليات النصوص والذاكرة",
            "عائلة تعليمات تعمل على مصدر RSI وهدف RDI. movs تنسخ، stos تكتب قيمة RAX/EAX في الهدف، lods تحمّل من المصدر إلى المركم، cmps تقارن، scas تفحص. الحجم يحدده اللاحقة b/w/d/q.",
            "cmps وscas تؤثران على أعلام المقارنة. اتجاه الزيادة/النقصان يحدده علم DF.",
            "rep movsb\nrep stosd\nrepe cmpsb",
            "هذه هي طريقة نسخ النصوص والمصفوفات على مستوى المعالج. تعليمة rep تكررها حتى ينتهي RCX."
        },
        {
            "rep,repe,repne,repz,repnz",
            "بادئة التكرار",
            "بادئة تكرر تعليمة النصوص التالية. rep تكرر حتى RCX=0، وrepe تكرر ما دام ZF=1، وrepne ما دام ZF=0. تستخدم مع movs/stos/cmps/scas.",
            "تعتمد على RCX وZF؛ ولا تغيّر الأعلام بنفسها.",
            "rep movsb\nrepne scasb",
            "rep movsb مع RCX كبير هي طريقة نسخ سريعة. repne scasb شائعة في دوال حساب طول النص."
        },
        {
            "lock",
            "بادئة القفل",
            "بادئة تجعل التعليمة التالية ذرّية على مستوى الذاكرة، فلا يستطيع خيط آخر تعديل القيمة في منتصف العملية. تستخدم مع add/inc/cmpxchg/xadd وغيرها.",
            "لا تغيّر الأعلام بنفسها.",
            "lock inc dword ptr [rcx]\nlock cmpxchg [rdx], r8",
            "وجود lock يعني أنك أمام متغير مشترك بين خيوط؛ ابحث عن دوال المزامنة."
        },
        {
            "movaps,movups,movdqa,movdqu,movss",
            "نقل بيانات SIMD",
            "تنقل 128-بت (أو 32-بت في movss) بين مسجلات XMM والذاكرة. movaps/movdqa تتطلب محاذاة، بينما movups/movdqu تعمل دون محاذاة. تستخدم في العمليات المتجهية ومعالجة النصوص بسرعة.",
            "لا تؤثر على أعلام المعالج العام.",
            "movaps xmm0, [rcx]\nmovdqu [rdx], xmm1",
            "كثرة تعليمات XMM تعني أن الدالة تعالج بيانات كبيرة أو نصوصًا أو رسومات أو تشفيرًا."
        },
        {
            "xorps,xorpd,pxor,vpxor",
            "تصفير/دمج متجهي",
            "تنفذ XOR على كل بتات مسجلات XMM/YMM/ZMM. xorps xmm0, xmm0 من أشهر طرق تصفير مسجل SIMD.",
            "لا تؤثر على أعلام المعالج العام.",
            "xorps xmm0, xmm0\npxor xmm1, xmm1",
            "لا تخلط بينها وبين xor العادي؛ هذه تعمل على 128 بت أو أكثر في وقت واحد."
        },
        {
            "cpuid",
            "معلومات المعالج",
            "تسأل المعالج عن معلوماته: الشركة المصنعة، الميزات المدعومة، عدد النوى، وغيرها. رقم الطلب يوضع في EAX، والنتائج تعود في EAX/EBX/ECX/EDX.",
            "تغيّر EAX وEBX وECX وEDX.",
            "cpuid",
            "تستخدمها البرامج للكشف عن دعم AVX أو للكشف عن بيئة افتراضية، وأيضًا بعض برامج الحماية."
        },
        {
            "rdtsc,rdtscp",
            "قراءة عدّاد الوقت",
            "تقرأ عدّاد الدورات (Time Stamp Counter) منذ إقلاع المعالج. النتيجة في EDX:EAX. تفيد في قياس الزمن وكشف التصحيح خطوة بخطوة.",
            "تغيّر EAX وEDX (وECX في rdtscp).",
            "rdtsc\nshl rdx, 32\nor rax, rdx",
            "استخدام rdtsc لمقارنة الزمن بين تعليمتين شائع في كشف المدقق (Anti-Debug) وفي القياسات الدقيقة."
        },
        {
            "endbr64,endbr32",
            "علامة هدف قفزة آمنة",
            "تعليمة خاصة بحماية Control Flow Integrity: تشير إلى أن هذا العنوان هدف صالح للقفزات غير المباشرة. لا تغيّر منطق البرنامج.",
            "لا تؤثر على الأعلام.",
            "endbr64",
            "تظهر في بداية الدوال المترجمة بمعايير CET الحديثة. يمكنك اعتبارها nop."
        },
        {
            "ud2",
            "تعليمة غير صالحة",
            "تسبب استثناء تعليمة غير صالحة بشكل متعمد. تستخدم لتعليم مسار لا يجب الوصول إليه (مثل assert أو unreachable) أو للكشف عن المدقق.",
            "لا تعود؛ تولّد استثناء.",
            "ud2",
            "وجود ud2 بعد فحص شرط قد يعني أن البرنامج يعتبر الوصول إلى هناك خطأً أو محاولة اكتشاف تصحيح."
        },
        {
            "sahf,lahf",
            "نقل أعلام إلى AH",
            "lahf تنسخ أعلام الحالة إلى AH، وsahf تستعيدها من AH. تستخدم في الكود القديم للحفاظ على الأعلام.",
            "lahf تغيّر AH؛ sahf تغيّر CF وPF وAF وZF وSF.",
            "lahf\nsahf",
            "نادرة في الكود الحديث، لكنها تظهر في دوال المقارنة المكتوبة بلغة التجميع."
        },
        {
            "in,out",
            "إدخال/إخراج من المنافذ",
            "تقرأ أو تكتب من منافذ الإدخال/الإخراج في المعالج. تحتاج صلاحية مستوى النواة، لذا لا تعمل عادة في برامج وضع المستخدم.",
            "لا تؤثر على الأعلام.",
            "in al, dx\nout dx, al",
            "ظهورها في برنامج عادي قد يكون كودًا قديمًا أو محاولة وصول لعتاد."
        }
    };

    const MnemonicInfo* findMnemonicInfo(const QString & mnemonic)
    {
        for(const auto & info : g_mnemonicHelp)
        {
            const QStringList aliases = QString::fromLatin1(info.aliases).split(QLatin1Char(','));
            if(aliases.contains(mnemonic))
                return &info;
        }
        return nullptr;
    }

    struct ApiInfo
    {
        const char* names;
        const char* title;
        const char* signature;
        const char* parameters;
        const char* returns;
        const char* notes;
    };

    static const ApiInfo g_apiHelp[] =
    {
        {
            "CreateFileA/CreateFileW",
            "فتح أو إنشاء ملف",
            "HANDLE CreateFileW(LPCWSTR lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode, LPSECURITY_ATTRIBUTES lpSecurityAttributes, DWORD dwCreationDisposition, DWORD dwFlagsAndAttributes, HANDLE hTemplateFile);",
            "lpFileName: مسار الملف (نص) | dwDesiredAccess: صلاحية الوصول مثل GENERIC_READ أو GENERIC_WRITE | dwShareMode: هل يمكن لبرامج أخرى فتح الملف في نفس الوقت؟ | lpSecurityAttributes: خصائص الأمان (غالبًا 0) | dwCreationDisposition: ماذا تفعل إذا كان الملف موجودًا أو غير موجود؟ | dwFlagsAndAttributes: خصائص إضافية مثل FILE_ATTRIBUTE_HIDDEN | hTemplateFile: قالب (غالبًا 0)",
            "يرجع مقبض الملف (HANDLE) عند النجاح، أو INVALID_HANDLE_VALUE (-1) عند الفشل.",
            "من أهم دوال تحليل البرامج: هنا تعرف أي ملف يحاول البرنامج فتحه أو إنشاؤه. بعدها راقب ReadFile/WriteFile."
        },
        {
            "ReadFile",
            "قراءة بيانات من ملف",
            "BOOL ReadFile(HANDLE hFile, LPVOID lpBuffer, DWORD nNumberOfBytesToRead, LPDWORD lpNumberOfBytesRead, LPOVERLAPPED lpOverlapped);",
            "hFile: مقبض الملف | lpBuffer: عنوان الذاكرة التي ستستقبل البيانات | nNumberOfBytesToRead: عدد البايتات المطلوب قراءتها | lpNumberOfBytesRead: مؤشر لمتغير يستقبل العدد الفعلي المقروء | lpOverlapped: للقراءة غير المتزامنة (غالبًا 0)",
            "يرجع nonzero عند النجاح و0 عند الفشل.",
            "راقب lpBuffer بعد انتهاء الدالة لترى البيانات المقروءة، وعدد البايتات في المتغير المشار إليه."
        },
        {
            "WriteFile",
            "كتابة بيانات إلى ملف",
            "BOOL WriteFile(HANDLE hFile, LPCVOID lpBuffer, DWORD nNumberOfBytesToWrite, LPDWORD lpNumberOfBytesWritten, LPOVERLAPPED lpOverlapped);",
            "hFile: مقبض الملف | lpBuffer: عنوان البيانات المراد كتابتها | nNumberOfBytesToWrite: عدد البايتات | lpNumberOfBytesWritten: مؤشر لعدد البايتات المكتوبة | lpOverlapped: غير متزامن (غالبًا 0)",
            "يرجع nonzero عند النجاح و0 عند الفشل.",
            "إذا كان lpBuffer يشير إلى نص أو بيانات مشفرة، يمكنك متابعة الذاكرة عند ذلك العنوان لمعرفة ما يُكتب."
        },
        {
            "CloseHandle",
            "إغلاق مقبض",
            "BOOL CloseHandle(HANDLE hObject);",
            "hObject: مقبض ملف أو عملية أو خيط أو حدث...",
            "يرجع nonzero عند النجاح.",
            "إغلاق المقبض لا يعني بالضرورة حذف الملف؛ فقط تحرير المقبض من هذه العملية."
        },
        {
            "VirtualAlloc,VirtualAllocEx",
            "حجز ذاكرة",
            "LPVOID VirtualAlloc(LPVOID lpAddress, SIZE_T dwSize, DWORD flAllocationType, DWORD flProtect);",
            "lpAddress: عنوان مطلوب (غالبًا 0 ليختار النظام) | dwSize: الحجم بالبايت | flAllocationType: MEM_COMMIT أو MEM_RESERVE | flProtect: صلاحيات مثل PAGE_READWRITE أو PAGE_EXECUTE_READWRITE",
            "يرجع عنوان الذاكرة المحجوزة أو 0 عند الفشل.",
            "PAGE_EXECUTE_READWRITE مع VirtualAlloc من أشهر مؤشرات حقن الكود أو فك التشفير في الذاكرة."
        },
        {
            "VirtualProtect,VirtualProtectEx",
            "تغيير صلاحيات ذاكرة",
            "BOOL VirtualProtect(LPVOID lpAddress, SIZE_T dwSize, DWORD flNewProtect, PDWORD lpflOldProtect);",
            "lpAddress: بداية الصفحة | dwSize: الحجم | flNewProtect: الصلاحية الجديدة | lpflOldProtect: مؤشر لحفظ الصلاحية القديمة",
            "يرجع nonzero عند النجاح.",
            "تستخدمها البرامج لجعل ذاكرة قابلة للتنفيذ بعد فك تشفير كود، أو لجعل كود قابلًا للكتابة أثناء التعديل الذاتي."
        },
        {
            "VirtualFree,VirtualFreeEx",
            "تحرير ذاكرة",
            "BOOL VirtualFree(LPVOID lpAddress, SIZE_T dwSize, DWORD dwFreeType);",
            "lpAddress: العنوان | dwSize: الحجم (0 مع MEM_RELEASE) | dwFreeType: MEM_RELEASE أو MEM_DECOMMIT",
            "يرجع nonzero عند النجاح.",
            "غالبًا تظهر في نهاية دالة فك تشفير أو بعد نسخ بيانات مؤقتة."
        },
        {
            "LoadLibraryA/LoadLibraryW,LoadLibraryExA/LoadLibraryExW",
            "تحميل مكتبة DLL",
            "HMODULE LoadLibraryW(LPCWSTR lpLibFileName);",
            "lpLibFileName: اسم أو مسار ملف DLL",
            "يرجع مقبض المكتبة (HMODULE) أو 0 عند الفشل.",
            "بعدها استدعاء GetProcAddress شائع جدًا. راقب اسم المكتبة والاسم المطلوب للكشف عن دوال مخفية."
        },
        {
            "GetProcAddress",
            "الحصول على عنوان دالة",
            "FARPROC GetProcAddress(HMODULE hModule, LPCSTR lpProcName);",
            "hModule: مقبض المكتبة | lpProcName: اسم الدالة (نص ASCII) أو رقم ترتيبي (Ordinal)",
            "يرجع عنوان الدالة أو 0 عند الفشل.",
            "يمكنك تنفيذ الأمر bp GetProcAddress ثم رؤية كل الدوال التي يحاول البرنامج الوصول إليها بالاسم."
        },
        {
            "GetModuleHandleA/GetModuleHandleW",
            "الحصول على مقبض وحدة محملة",
            "HMODULE GetModuleHandleW(LPCWSTR lpModuleName);",
            "lpModuleName: اسم المكتبة (مثل kernel32.dll) أو 0 للحصول على الوحدة الحالية",
            "يرجع HMODULE أو 0 إذا لم تكن محملة.",
            "بدون اسم ترجع مقبض EXE الحالي؛ مع اسم ترجع مقبض DLL إن كانت محملة بالفعل."
        },
        {
            "MessageBoxA/MessageBoxW",
            "عرض صندوق رسالة",
            "int MessageBoxW(HWND hWnd, LPCWSTR lpText, LPCWSTR lpCaption, UINT uType);",
            "hWnd: نافذة المالك (0 للا شيء) | lpText: نص الرسالة | lpCaption: عنوان النافذة | uType: الأزرار والأيقونة",
            "يرجع رقم الزر الذي ضغطه المستخدم.",
            "تظهر في برامج مبتدئة كثيرة بدل رسائل الخطأ، أو في برامج الفدية بعد التشفير. راقب النص في RCX/RDX."
        },
        {
            "ExitProcess",
            "إنهاء العملية",
            "VOID ExitProcess(UINT uExitCode);",
            "uExitCode: رمز الخروج",
            "لا ترجع.",
            "إذا وضعت نقطة توقف هنا سترى نهاية البرنامج. لا تخلط بينها وبين TerminateProcess التي تُنهي عملية أخرى."
        },
        {
            "WinExec",
            "تشغيل برنامج",
            "UINT WinExec(LPCSTR lpCmdLine, UINT uCmdShow);",
            "lpCmdLine: سطر الأوامر | uCmdShow: شكل النافذة (SW_SHOW وغيرها)",
            "يرجع قيمة أكبر من 31 عند النجاح.",
            "دالة قديمة لكنها شائعة في البرامج البسيطة والبرمجيات الخبيثة الصغيرة."
        },
        {
            "ShellExecuteA/ShellExecuteW",
            "تشغيل ملف أو رابط",
            "HINSTANCE ShellExecuteW(HWND hwnd, LPCWSTR lpOperation, LPCWSTR lpFile, LPCWSTR lpParameters, LPCWSTR lpDirectory, INT nShowCmd);",
            "hwnd: النافذة | lpOperation: open أو runas أو print | lpFile: الملف/الرابط | lpParameters: معاملات | lpDirectory: مجلد العمل | nShowCmd: عرض النافذة",
            "يرجع قيمة أكبر من 32 عند النجاح.",
            "استخدمها لمعرفة إن كان البرنامج يفتح رابطًا أو يشغّل ملفًا خارجيًا."
        },
        {
            "CreateProcessA/CreateProcessW",
            "إنشاء عملية جديدة",
            "BOOL CreateProcessW(LPCWSTR lpApplicationName, LPWSTR lpCommandLine, LPSECURITY_ATTRIBUTES lpProcessAttributes, LPSECURITY_ATTRIBUTES lpThreadAttributes, BOOL bInheritHandles, DWORD dwCreationFlags, LPVOID lpEnvironment, LPCWSTR lpCurrentDirectory, LPSTARTUPINFOW lpStartupInfo, LPPROCESS_INFORMATION lpProcessInformation);",
            "lpApplicationName: مسار الملف | lpCommandLine: سطر الأوامر | lpProcessAttributes: أمان العملية | lpThreadAttributes: أمان الخيط | bInheritHandles: وراثة المقابض | dwCreationFlags: خيارات الإنشاء | lpEnvironment: البيئة | lpCurrentDirectory: مجلد العمل | lpStartupInfo: معلومات البداية | lpProcessInformation: معلومات العملية والخيط الجديدين",
            "يرجع nonzero عند النجاح.",
            "الدالة الأكثر استخدامًا لتشغيل برامج أخرى. راقب lpApplicationName وlpCommandLine في RDX/R8/R9 حسب ترتيب المعاملات."
        },
        {
            "RegOpenKeyExA/RegOpenKeyExW",
            "فتح مفتاح في الريجستري",
            "LSTATUS RegOpenKeyExW(HKEY hKey, LPCWSTR lpSubKey, DWORD ulOptions, REGSAM samDesired, PHKEY phkResult);",
            "hKey: جذر مثل HKEY_CURRENT_USER | lpSubKey: مسار المفتاح | ulOptions: خيارات (0) | samDesired: صلاحيات القراءة/الكتابة | phkResult: مؤشر يستقبل مقبض المفتاح",
            "يرجع ERROR_SUCCESS (0) عند النجاح.",
            "غالبًا يتبعها RegQueryValueEx أو RegSetValueEx. راقب مسار المفتاح في RDX؛ قد يكون مرتبطًا بالبدء التلقائي (Run)."
        },
        {
            "RegSetValueExA/RegSetValueExW",
            "كتابة قيمة في الريجستري",
            "LSTATUS RegSetValueExW(HKEY hKey, LPCWSTR lpValueName, DWORD Reserved, DWORD dwType, const BYTE* lpData, DWORD cbData);",
            "hKey: مقبض المفتاح المفتوح | lpValueName: اسم القيمة | Reserved: محجوز (0) | dwType: نوع البيانات مثل REG_SZ | lpData: البيانات | cbData: حجم البيانات",
            "يرجع ERROR_SUCCESS عند النجاح.",
            "إذا رأيت هذه الدالة مع مفتاح Run فاعلم أن البرنامج يثبّت نفسه للتشغيل التلقائي."
        },
        {
            "RegQueryValueExA/RegQueryValueExW",
            "قراءة قيمة من الريجستري",
            "LSTATUS RegQueryValueExW(HKEY hKey, LPCWSTR lpValueName, LPDWORD lpReserved, LPDWORD lpType, LPBYTE lpData, LPDWORD lpcbData);",
            "hKey: مقبض المفتاح | lpValueName: اسم القيمة | lpReserved: 0 | lpType: نوع البيانات | lpData: مؤشر يستقبل البيانات | lpcbData: حجم البيانات",
            "يرجع ERROR_SUCCESS عند النجاح.",
            "تستخدمها البرامج لمعرفة إعدادات النظام أو للكشف عن بيئة التحليل."
        },
        {
            "InternetOpenA/InternetOpenW",
            "بدء جلسة إنترنت",
            "HINTERNET InternetOpenW(LPCWSTR lpszAgent, DWORD dwAccessType, LPCWSTR lpszProxy, LPCWSTR lpszProxyBypass, DWORD dwFlags);",
            "lpszAgent: اسم المتصفح/البرنامج | dwAccessType: نوع الاتصال المباشر أو عبر Proxy | lpszProxy: عنوان البروكسي | lpszProxyBypass: استثناءات البروكسي | dwFlags: خيارات",
            "يرجع مقبض جلسة الإنترنت أو 0.",
            "بداية سلسلة دوال WinINet. إذا ظهرت فغالبًا البرنامج يتصل بالإنترنت."
        },
        {
            "InternetConnectA/InternetConnectW",
            "فتح اتصال بخادم",
            "HINTERNET InternetConnectW(HINTERNET hInternet, LPCWSTR lpszServerName, INTERNET_PORT nServerPort, LPCWSTR lpszUserName, LPCWSTR lpszPassword, DWORD dwService, DWORD dwFlags, DWORD_PTR dwContext);",
            "hInternet: جلسة الإنترنت | lpszServerName: عنوان الخادم | nServerPort: المنفذ | lpszUserName: المستخدم | lpszPassword: كلمة المرور | dwService: HTTP/FTP | dwFlags: خيارات | dwContext: سياق",
            "يرجع مقبض الاتصال أو 0.",
            "راقب اسم الخادم والمنفذ؛ هذه أهم معلومة عند تحليل اتصال بعيد."
        },
        {
            "HttpOpenRequestA/HttpOpenRequestW",
            "تكوين طلب HTTP",
            "HINTERNET HttpOpenRequestW(HINTERNET hConnect, LPCWSTR lpszVerb, LPCWSTR lpszObjectName, LPCWSTR lpszVersion, LPCWSTR lpszReferrer, LPCWSTR* lplpszAcceptTypes, DWORD dwFlags, DWORD_PTR dwContext);",
            "hConnect: اتصال الإنترنت | lpszVerb: GET أو POST | lpszObjectName: مسار الصفحة | lpszVersion: إصدار HTTP | lpszReferrer: المرجع | lplpszAcceptTypes: الأنواع المقبولة | dwFlags: خيارات | dwContext: سياق",
            "يرجع مقبض الطلب أو 0.",
            "راقب GET/POST والمسار لمعرفة ما يطلبه البرنامج من الخادم."
        },
        {
            "HttpSendRequestA/HttpSendRequestW",
            "إرسال طلب HTTP",
            "BOOL HttpSendRequestW(HINTERNET hRequest, LPCWSTR lpszHeaders, DWORD dwHeadersLength, LPVOID lpOptional, DWORD dwOptionalLength);",
            "hRequest: مقبض الطلب | lpszHeaders: الهيدرات الإضافية | dwHeadersLength: طولها | lpOptional: جسم الطلب (POST) | dwOptionalLength: طوله",
            "يرجع nonzero عند النجاح.",
            "إذا كان هناك POST فراقب lpOptional؛ قد يحتوي بيانات مسروقة أو أوامر للخادم."
        },
        {
            "InternetReadFile",
            "قراءة بيانات من الإنترنت",
            "BOOL InternetReadFile(HINTERNET hFile, LPVOID lpBuffer, DWORD dwNumberOfBytesToRead, LPDWORD lpdwNumberOfBytesRead);",
            "hFile: مقبض الاتصال/الطلب | lpBuffer: عنوان استقبال البيانات | dwNumberOfBytesToRead: العدد المطلوب | lpdwNumberOfBytesRead: العدد الفعلي",
            "يرجع nonzero عند النجاح.",
            "بعدها راقب lpBuffer؛ غالبًا ستجد استجابة الخادم أو ملفًا يتم تنزيله."
        },
        {
            "URLDownloadToFileA/URLDownloadToFileW",
            "تنزيل ملف من رابط",
            "HRESULT URLDownloadToFileW(LPUNKNOWN pCaller, LPCWSTR szURL, LPCWSTR szFileName, DWORD dwReserved, LPBINDSTATUSCALLBACK lpfnCB);",
            "pCaller: كائن COM (غالبًا 0) | szURL: رابط التنزيل | szFileName: مسار الحفظ | dwReserved: 0 | lpfnCB: دالة حالة (غالبًا 0)",
            "يرجع S_OK عند النجاح.",
            "دالة خطيرة شائعة في برامج التنزيل والبرمجيات الخبيثة. راقب الرابط ومسار الحفظ."
        },
        {
            "WSAStartup",
            "تهيئة مكتبة الشبكة",
            "int WSAStartup(WORD wVersionRequested, LPWSADATA lpWSAData);",
            "wVersionRequested: إصدار Winsock | lpWSAData: مؤشر لاستقبال معلومات المكتبة",
            "يرجع 0 عند النجاح.",
            "أول دالة في أي برنامج يستخدم socket على ويندوز. وجودها يعني أن البرنامج يستعد للاتصال بالشبكة."
        },
        {
            "socket",
            "إنشاء مقبس شبكة",
            "SOCKET socket(int af, int type, int protocol);",
            "af: عائلة العنوان مثل AF_INET | type: SOCK_STREAM (TCP) أو SOCK_DGRAM (UDP) | protocol: عادة 0",
            "يرجع مقبسًا أو INVALID_SOCKET.",
            "بعدها connect (للاتصال بخادم) أو bind/listen/accept (للاستقبال)."
        },
        {
            "connect",
            "الاتصال بخادم",
            "int connect(SOCKET s, const struct sockaddr* name, int namelen);",
            "s: المقبس | name: عنوان IP والمنفذ | namelen: حجم بنية العنوان",
            "يرجع 0 عند النجاح.",
            "راقب بنية sockaddr في RDX؛ تحتوي عائلة العنوان ثم المنفذ (Big Endian) ثم IP."
        },
        {
            "send,WSASend",
            "إرسال بيانات عبر الشبكة",
            "int send(SOCKET s, const char* buf, int len, int flags);",
            "s: المقبس | buf: البيانات | len: الطول | flags: عادة 0",
            "يرجع عدد البايتات المرسلة أو SOCKET_ERROR.",
            "راقب buf؛ هنا تجد البيانات التي يرسلها البرنامج إلى الخادم."
        },
        {
            "recv,WSARecv",
            "استقبال بيانات من الشبكة",
            "int recv(SOCKET s, char* buf, int len, int flags);",
            "s: المقبس | buf: ذاكرة الاستقبال | len: الحجم | flags: عادة 0",
            "يرجع عدد البايتات المستقبلة أو 0 عند إغلاق الاتصال.",
            "راقب buf بعد الدالة؛ هنا تجد استجابة الخادم أو أوامر التحكم."
        },
        {
            "CreateThread",
            "إنشاء خيط جديد",
            "HANDLE CreateThread(LPSECURITY_ATTRIBUTES lpThreadAttributes, SIZE_T dwStackSize, LPTHREAD_START_ROUTINE lpStartAddress, LPVOID lpParameter, DWORD dwCreationFlags, LPDWORD lpThreadId);",
            "lpThreadAttributes: أمان (0) | dwStackSize: حجم المكدس (0 = افتراضي) | lpStartAddress: عنوان دالة الخيط | lpParameter: معامل للخيط | dwCreationFlags: 0 للتنفيذ الفوري | lpThreadId: مؤشر لرقم الخيط",
            "يرجع مقبض الخيط أو 0.",
            "راقب lpStartAddress؛ إذا كان يشير إلى ذاكرة محجوزة حديثًا فهذا قد يكون كودًا محقونًا يعمل في خيط منفصل."
        },
        {
            "WaitForSingleObject,WaitForMultipleObjects",
            "انتظار كائن",
            "DWORD WaitForSingleObject(HANDLE hHandle, DWORD dwMilliseconds);",
            "hHandle: مقبض الكائن | dwMilliseconds: مدة الانتظار (INFINITE للانتظار الدائم)",
            "يرجع WAIT_OBJECT_0 عند الإشارة أو WAIT_TIMEOUT.",
            "تظهر مع الخيوط والمزامنة؛ قد تنتظر انتهاء خيط أو حدثًا."
        },
        {
            "OpenProcess",
            "فتح عملية أخرى",
            "HANDLE OpenProcess(DWORD dwDesiredAccess, BOOL bInheritHandle, DWORD dwProcessId);",
            "dwDesiredAccess: صلاحيات مثل PROCESS_VM_READ أو PROCESS_ALL_ACCESS | bInheritHandle: وراثة المقبض | dwProcessId: رقم العملية",
            "يرجع مقبض العملية أو 0.",
            "فتح عملية أخرى بصلاحيات قراءة/كتابة الذاكرة هو أول خطوة في الحقن أو سرقة البيانات."
        },
        {
            "ReadProcessMemory",
            "قراءة ذاكرة عملية أخرى",
            "BOOL ReadProcessMemory(HANDLE hProcess, LPCVOID lpBaseAddress, LPVOID lpBuffer, SIZE_T nSize, SIZE_T* lpNumberOfBytesRead);",
            "hProcess: مقبض العملية | lpBaseAddress: عنوان المصدر | lpBuffer: عنوان الوجهة في عملية التحليل | nSize: الحجم | lpNumberOfBytesRead: العدد المقروء",
            "يرجع nonzero عند النجاح.",
            "تظهر في أدوات التحليل والبرمجيات الخبيثة التي تسرق بيانات من عملية أخرى."
        },
        {
            "WriteProcessMemory",
            "الكتابة في ذاكرة عملية أخرى",
            "BOOL WriteProcessMemory(HANDLE hProcess, LPVOID lpBaseAddress, LPCVOID lpBuffer, SIZE_T nSize, SIZE_T* lpNumberOfBytesWritten);",
            "hProcess: مقبض العملية | lpBaseAddress: عنوان الوجهة | lpBuffer: البيانات | nSize: الحجم | lpNumberOfBytesWritten: العدد المكتوب",
            "يرجع nonzero عند النجاح.",
            "كتابة كود في عملية أخرى ثم CreateRemoteThread هو نمط حقن شهير. راقب البيانات المكتوبة."
        },
        {
            "IsDebuggerPresent",
            "كشف المدقق",
            "BOOL IsDebuggerPresent();",
            "لا معاملات.",
            "يرجع nonzero إذا كان البرنامج تحت مدقق.",
            "من أشهر تقنيات Anti-Debug. يمكنك تجاوزها بتعديل قيمة الإرجاع أو تفعيل خيار إخفاء المدقق في x64dbg."
        },
        {
            "CheckRemoteDebuggerPresent",
            "كشف مدقق عملية أخرى",
            "BOOL CheckRemoteDebuggerPresent(HANDLE hProcess, PBOOL pbDebuggerPresent);",
            "hProcess: مقبض العملية | pbDebuggerPresent: مؤشر لمتغير يستقبل النتيجة",
            "يرجع nonzero عند نجاح الفحص.",
            "تستخدمها البرامج لكشف المدقق حتى لو كان مخفيًا عن IsDebuggerPresent."
        },
        {
            "Sleep",
            "إيقاف مؤقت",
            "VOID Sleep(DWORD dwMilliseconds);",
            "dwMilliseconds: مدة الانتظار بالمللي ثانية",
            "لا ترجع قيمة.",
            "تظهر في الحلقات التي تنتظر حدثًا أو في البرمجيات الخبيثة لتقليل الضجيج وتجنب كشفها."
        },
        {
            "GetTickCount,GetTickCount64",
            "قراءة وقت التشغيل",
            "DWORD GetTickCount();",
            "لا معاملات.",
            "يرجع عدد المللي ثانية منذ إقلاع النظام.",
            "تستخدم لقياس الزمن أو كشف التصحيح إذا تغيرت القيمة بشكل غير متوقع بين تعليمتين."
        },
        {
            "GetLastError",
            "آخر رمز خطأ",
            "DWORD GetLastError();",
            "لا معاملات.",
            "يرجع رمز الخطأ الأخير للخيط الحالي.",
            "بعد فشل دالة API استدع GetLastError لمعرفة السبب. في x64dbg يوجد عمود خاص برمز الخطأ."
        },
        {
            "malloc",
            "حجز ذاكرة (CRT)",
            "void* malloc(size_t size);",
            "size: عدد البايتات المطلوبة.",
            "يرجع مؤشرًا للذاكرة أو NULL.",
            "دالة مكتبة C لتخصيص ذاكرة على الكومة (Heap). تظهر في البرامج المترجمة بلغة C/C++."
        },
        {
            "free",
            "تحرير ذاكرة (CRT)",
            "void free(void* ptr);",
            "ptr: المؤشر المراد تحريره.",
            "لا ترجع قيمة.",
            "يجب أن يكون ptr ناتج malloc/calloc/realloc. تحرير مؤشر غير صالح يسبب انهيارًا."
        },
        {
            "memcpy,memmove",
            "نسخ ذاكرة",
            "void* memcpy(void* dest, const void* src, size_t count);",
            "dest: الوجهة | src: المصدر | count: عدد البايتات",
            "يرجع dest.",
            "هي أساس النسخ في البرامج. إذا رأيتها مع حجم كبير فقد تكون نسخًا لملف أو فك تشفير."
        },
        {
            "memset",
            "ملء ذاكرة بقيمة",
            "void* memset(void* dest, int value, size_t count);",
            "dest: الوجهة | value: القيمة (بايت) | count: العدد",
            "يرجع dest.",
            "غالبًا تستخدم لتصفير بنية أو مصفوفة قبل استخدامها."
        },
        {
            "strlen",
            "حساب طول نص",
            "size_t strlen(const char* str);",
            "str: مؤشر النص المنتهي بـ 0.",
            "يرجع عدد الأحرف بدون البايت الصفري.",
            "تظهر كثيرًا قبل malloc لنسخ نص. في x64dbg راقب RCX للوصول إلى النص."
        },
        {
            "strcmp",
            "مقارنة نصين",
            "int strcmp(const char* str1, const char* str2);",
            "str1: النص الأول | str2: النص الثاني.",
            "0 إذا تساويا، وقيمة سالبة/موجبة حسب الفرق.",
            "بعدها غالبًا test eax, eax ثم jz/jnz. يمكنك قراءة النصين من RCX وRDX."
        },
        {
            "printf",
            "طباعة منسقة",
            "int printf(const char* format, ...);",
            "format: نص التنسيق | المعاملات الإضافية حسب %d/%s/%x...",
            "يرجع عدد الأحرف المطبوعة.",
            "في x64 المعاملات الإضافية بعد الأربعة الأولى توضع على المكدس. راقب format أولًا لتفهم الباقي."
        },
        {
            "fopen",
            "فتح ملف (CRT)",
            "FILE* fopen(const char* filename, const char* mode);",
            "filename: المسار | mode: r أو w أو rb أو wb...",
            "يرجع مؤشر FILE أو NULL.",
            "دالة مكتبة C، شائعة في البرامج الصغيرة والمحمولة بدل CreateFileW."
        }
    };

    const ApiInfo* findApiInfo(const QString & functionName)
    {
        QString name = functionName.trimmed();
        int separator = name.lastIndexOf(QLatin1Char('.'));
        if(separator >= 0)
            name = name.mid(separator + 1);
        separator = name.lastIndexOf(QLatin1Char('!'));
        if(separator >= 0)
            name = name.mid(separator + 1);
        name = name.toLower();
        while(name.startsWith(QLatin1Char('_')))
            name = name.mid(1);
        for(const auto & info : g_apiHelp)
        {
            const QStringList aliases = QString::fromLatin1(info.names).split(QLatin1Char('/'));
            for(const auto & alias : aliases)
            {
                if(name == alias.toLower())
                    return &info;
            }
        }
        return nullptr;
    }

    QString normalizeMnemonic(const QString & instruction)
    {
        const QStringList tokens = instruction.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        static const QStringList prefixes =
        {
            QStringLiteral("lock"), QStringLiteral("rep"), QStringLiteral("repe"), QStringLiteral("repne"),
            QStringLiteral("repz"), QStringLiteral("repnz"), QStringLiteral("bnd"), QStringLiteral("notrack"),
            QStringLiteral("xacquire"), QStringLiteral("xrelease")
        };
        for(const auto & token : tokens)
        {
            const QString lower = token.toLower();
            if(prefixes.contains(lower))
                continue;
            return lower;
        }
        return QString();
    }

    const MnemonicInfo* findMnemonicInfoSmart(const QString & mnemonic)
    {
        const MnemonicInfo* info = findMnemonicInfo(mnemonic);
        if(info)
            return info;
        if(mnemonic.startsWith(QLatin1Char('v')) && mnemonic.size() > 1)
        {
            info = findMnemonicInfo(mnemonic.mid(1));
            if(info)
                return info;
        }
        if(mnemonic.endsWith(QLatin1Char('q')) && mnemonic.size() > 1)
        {
            info = findMnemonicInfo(mnemonic.left(mnemonic.size() - 1));
            if(info)
                return info;
        }
        return nullptr;
    }

    bool registerValueFromDump(const REGDUMP_AVX512 & dump, const QString & rawName, duint & value)
    {
        QString name = rawName.trimmed().toLower();
        name.remove(QStringLiteral("ptr"));
        name = name.trimmed();
        if(name.isEmpty())
            return false;

        duint full = 0;
        int width = 0;
        bool highByte = false;
        auto set = [&](duint v, int w, bool high = false)
        {
            full = v;
            width = w;
            highByte = high;
        };

        if(name == QStringLiteral("rax"))
            set(dump.regcontext.cax, 64);
        else if(name == QStringLiteral("eax"))
            set(dump.regcontext.cax, 32);
        else if(name == QStringLiteral("ax"))
            set(dump.regcontext.cax, 16);
        else if(name == QStringLiteral("al"))
            set(dump.regcontext.cax, 8);
        else if(name == QStringLiteral("ah"))
            set(dump.regcontext.cax, 8, true);
        else if(name == QStringLiteral("rbx"))
            set(dump.regcontext.cbx, 64);
        else if(name == QStringLiteral("ebx"))
            set(dump.regcontext.cbx, 32);
        else if(name == QStringLiteral("bx"))
            set(dump.regcontext.cbx, 16);
        else if(name == QStringLiteral("bl"))
            set(dump.regcontext.cbx, 8);
        else if(name == QStringLiteral("rcx"))
            set(dump.regcontext.ccx, 64);
        else if(name == QStringLiteral("ecx"))
            set(dump.regcontext.ccx, 32);
        else if(name == QStringLiteral("cx"))
            set(dump.regcontext.ccx, 16);
        else if(name == QStringLiteral("cl"))
            set(dump.regcontext.ccx, 8);
        else if(name == QStringLiteral("rdx"))
            set(dump.regcontext.cdx, 64);
        else if(name == QStringLiteral("edx"))
            set(dump.regcontext.cdx, 32);
        else if(name == QStringLiteral("dx"))
            set(dump.regcontext.cdx, 16);
        else if(name == QStringLiteral("dl"))
            set(dump.regcontext.cdx, 8);
        else if(name == QStringLiteral("rsi"))
            set(dump.regcontext.csi, 64);
        else if(name == QStringLiteral("esi"))
            set(dump.regcontext.csi, 32);
        else if(name == QStringLiteral("si"))
            set(dump.regcontext.csi, 16);
        else if(name == QStringLiteral("rdi"))
            set(dump.regcontext.cdi, 64);
        else if(name == QStringLiteral("edi"))
            set(dump.regcontext.cdi, 32);
        else if(name == QStringLiteral("di"))
            set(dump.regcontext.cdi, 16);
        else if(name == QStringLiteral("rbp"))
            set(dump.regcontext.cbp, 64);
        else if(name == QStringLiteral("ebp"))
            set(dump.regcontext.cbp, 32);
        else if(name == QStringLiteral("bp"))
            set(dump.regcontext.cbp, 16);
        else if(name == QStringLiteral("rsp"))
            set(dump.regcontext.csp, 64);
        else if(name == QStringLiteral("esp"))
            set(dump.regcontext.csp, 32);
        else if(name == QStringLiteral("sp"))
            set(dump.regcontext.csp, 16);
        else if(name == QStringLiteral("rip"))
            set(dump.regcontext.cip, 64);
        else if(name == QStringLiteral("eip"))
            set(dump.regcontext.cip, 32);
        else if(name == QStringLiteral("eflags") || name == QStringLiteral("rflags") || name == QStringLiteral("flags"))
            set(dump.regcontext.eflags, 32);
#ifdef _WIN64
        else if(name.startsWith(QLatin1Char('r')) && name.size() >= 2 && name.at(1).isDigit())
        {
            int position = 1;
            int number = 0;
            while(position < name.size() && name.at(position).isDigit())
            {
                number = number * 10 + name.at(position).digitValue();
                position++;
            }
            if(number >= 8 && number <= 15)
            {
                duint registerValue = 0;
                switch(number)
                {
                case 8:
                    registerValue = dump.regcontext.r8;
                    break;
                case 9:
                    registerValue = dump.regcontext.r9;
                    break;
                case 10:
                    registerValue = dump.regcontext.r10;
                    break;
                case 11:
                    registerValue = dump.regcontext.r11;
                    break;
                case 12:
                    registerValue = dump.regcontext.r12;
                    break;
                case 13:
                    registerValue = dump.regcontext.r13;
                    break;
                case 14:
                    registerValue = dump.regcontext.r14;
                    break;
                case 15:
                    registerValue = dump.regcontext.r15;
                    break;
                default:
                    break;
                }
                const QString suffix = name.mid(position);
                if(suffix.isEmpty())
                    set(registerValue, 64);
                else if(suffix == QStringLiteral("d"))
                    set(registerValue, 32);
                else if(suffix == QStringLiteral("w"))
                    set(registerValue, 16);
                else if(suffix == QStringLiteral("b"))
                    set(registerValue, 8);
            }
        }
#endif // _WIN64

        if(width == 0)
            return false;
        if(width == 64)
            value = full;
        else if(width == 32)
            value = full & 0xFFFFFFFFULL;
        else if(width == 16)
            value = full & 0xFFFFULL;
        else
            value = highByte ? ((full >> 8) & 0xFFULL) : (full & 0xFFULL);
        return true;
    }

    QString formatValue(duint value)
    {
        return QStringLiteral("%1").arg(ToPtrString(value));
    }

    QString previewValueAt(duint value)
    {
        if(value == 0)
            return QStringLiteral("NULL (0)");
        QStringList parts;
        parts << formatValue(value);
        const QString label = labelAt(value);
        const QString module = moduleNameAt(value);
        if(!label.isEmpty())
            parts << label;
        else if(!module.isEmpty())
        {
            duint base = DbgFunctions()->ModBaseFromAddr(value);
            parts << QStringLiteral("%1+0x%2").arg(module, QString::number(value - base, 16).toUpper());
        }
        const QString stringValue = readableStringAt(value);
        if(!stringValue.isEmpty() && stringValue.size() >= 2)
        {
            QString trimmed = stringValue;
            if(trimmed.size() > 80)
                trimmed = trimmed.left(80) + QStringLiteral("...");
            parts << xtr(QStringLiteral("نص: \"%1\"")).arg(trimmed);
        }
        return parts.join(QStringLiteral(" — "));
    }
}

namespace
{
    QString buildOperandSection(const DISASM_INSTR & instr, const BASIC_INSTRUCTION_INFO & basic,
                                const REGDUMP_AVX512 & regs, bool haveRegs)
    {
        if(instr.argcount <= 0)
            return sectionCard(xtr(QStringLiteral("المعاملات")),
                               xtr(QStringLiteral("<p>هذه التعليمة لا تحتاج إلى معاملات؛ فهي تعمل على حالة المعالج أو المكدس مباشرة.</p>")));

        QString rows;
        for(int i = 0; i < instr.argcount; i++)
        {
            const DISASM_ARG & arg = instr.arg[i];
            QString argText = QString::fromLatin1(arg.mnemonic).trimmed();
            if(argText.isEmpty())
                argText = xtr(QStringLiteral("(غير معروف)"));

            QString details;
            if(arg.type == arg_memory)
            {
                QStringList info;
                info << xtr(QStringLiteral("<b>نوع المعامل:</b> ذاكرة — القيمة تُقرأ من العنوان الموجود بين الأقواس."));
                info << xtr(QStringLiteral("<b>التعبير:</b> %1")).arg(codeText(argText));

                int size = 8;
                if(i == 0 && (basic.type & TYPE_MEMORY))
                    size = basic.memory.size;
                info << xtr(QStringLiteral("<b>حجم البيانات:</b> %1")).arg(memorySizeName(static_cast<MEMORY_SIZE>(size)));

                info << xtr(QStringLiteral("<b>العنوان الفعلي الآن:</b> %1")).arg(hexAndDecimal(arg.value));
                if(DbgMemIsValidReadPtr(arg.value))
                {
                    info << xtr(QStringLiteral("<b>القيمة المخزنة في الذاكرة:</b> %1")).arg(hexAndDecimal(arg.memvalue));
                    const QString pointerPreview = previewValueAt(arg.memvalue);
                    if(!pointerPreview.isEmpty() && arg.memvalue != 0)
                        info << xtr(QStringLiteral("<b>تفسير القيمة:</b> %1")).arg(htmlEscape(pointerPreview));
                }
                else
                {
                    info << xtr(QStringLiteral("<div class=\"warn\">هذا العنوان غير قابل للقراءة حاليًا؛ قد تكون القيمة غير مهيأة أو أن المؤشر غير صالح.</div>"));
                }

                if(argText.contains(QStringLiteral("rsp"), Qt::CaseInsensitive) || argText.contains(QStringLiteral("rbp"), Qt::CaseInsensitive) ||
                        argText.contains(QStringLiteral("esp"), Qt::CaseInsensitive) || argText.contains(QStringLiteral("ebp"), Qt::CaseInsensitive))
                {
                    if(argText.contains(QStringLiteral("rbp-"), Qt::CaseInsensitive) || argText.contains(QStringLiteral("ebp-"), Qt::CaseInsensitive))
                        info << xtr(QStringLiteral("<b>دلالة سياقية:</b> غالبًا متغير محلي (Local Variable) داخل الدالة."));
                    else if(argText.contains(QStringLiteral("rbp+"), Qt::CaseInsensitive) || argText.contains(QStringLiteral("ebp+"), Qt::CaseInsensitive))
                        info << xtr(QStringLiteral("<b>دلالة سياقية:</b> غالبًا معامل مررته الدالة المستدعية (Argument) أو متغير محفوظ."));
                    else
                        info << xtr(QStringLiteral("<b>دلالة سياقية:</b> هذا عنوان على المكدس؛ انظر قسم المكدس بالأسفل."));
                }
                else if(argText.contains(QStringLiteral("rip"), Qt::CaseInsensitive))
                {
                    info << xtr(QStringLiteral("<b>دلالة سياقية:</b> عنوان نسبي بالنسبة لتعليمة RIP؛ يستخدم عادة للوصول إلى متغير عام أو نص ثابت."));
                }
                else if(argText.contains(QStringLiteral("rcx"), Qt::CaseInsensitive) || argText.contains(QStringLiteral("rdx"), Qt::CaseInsensitive) ||
                        argText.contains(QStringLiteral("r8"), Qt::CaseInsensitive) || argText.contains(QStringLiteral("r9"), Qt::CaseInsensitive))
                {
                    info << xtr(QStringLiteral("<b>دلالة سياقية:</b> قد يكون مؤشرًا إلى معامل دالة أو إلى بنية بيانات؛ راقب القيمة المشار إليها."));
                }
                if(argText.contains(QLatin1Char('*')))
                    info << xtr(QStringLiteral("<b>دلالة سياقية:</b> يوجد ضرب في التعبير، وغالبًا يستخدم لحساب عنوان عنصر داخل مصفوفة."));

                details = info.join(QStringLiteral("<br>"));
            }
            else
            {
                QStringList info;
                QString regDescription = registerDescription(argText);
                if(!regDescription.isEmpty())
                {
                    info << xtr(QStringLiteral("<b>نوع المعامل:</b> مسجل."));
                    info << xtr(QStringLiteral("<b>اسم المسجل:</b> %1")).arg(codeText(argText));
                    info << xtr(QStringLiteral("<b>وظيفته:</b> %1")).arg(htmlEscape(regDescription));
                    duint registerValue = arg.value;
                    if(haveRegs)
                        registerValueFromDump(regs, argText, registerValue);
                    info << xtr(QStringLiteral("<b>قيمته الآن:</b> %1")).arg(hexAndDecimal(registerValue));
                }
                else
                {
                    info << xtr(QStringLiteral("<b>نوع المعامل:</b> قيمة ثابتة (Immediate)."));
                    info << xtr(QStringLiteral("<b>القيمة:</b> %1")).arg(hexAndDecimal(arg.value));
                    if(arg.value >= 0x20 && arg.value <= 0x7E)
                        info << xtr(QStringLiteral("<b>حرف ASCII:</b> %1")).arg(codeText(QChar(static_cast<char>(arg.value))));
                }

                if(instr.type == instr_branch && i == 0)
                {
                    duint target = arg.value;
                    info << xtr(QStringLiteral("<b>عنوان الهدف:</b> %1")).arg(htmlEscape(describeAddress(target)));
                    const QString label = labelAt(target);
                    if(!label.isEmpty())
                        info << xtr(QStringLiteral("<b>اسم الهدف:</b> %1")).arg(htmlEscape(label));
                }
                details = info.join(QStringLiteral("<br>"));
            }

            rows += xtr(QStringLiteral("<h3>المعامل %1: %2</h3><div style=\"padding-right:12px;\">%3</div>"))
                    .arg(QString::number(i + 1), codeText(argText), details);
        }

        rows += xtr(QStringLiteral("<p class=\"muted\">ترتيب المعاملات في لغة التجميع هو: الهدف أولًا ثم المصدر (عكس ما قد تتوقعه من الرياضيات).</p>"));
        return sectionCard(xtr(QStringLiteral("المعاملات والقيم الحالية")), rows);
    }

    bool evaluateCondition(const ConditionInfo* condition, duint eflags)
    {
        if(!condition)
            return false;
        const bool cf = (eflags & (1ULL << 0)) != 0;
        const bool pf = (eflags & (1ULL << 2)) != 0;
        const bool zf = (eflags & (1ULL << 6)) != 0;
        const bool sf = (eflags & (1ULL << 7)) != 0;
        const bool of = (eflags & (1ULL << 11)) != 0;
        const QString code = QString::fromLatin1(condition->codes).split(QLatin1Char(',')).first();
        if(code == QStringLiteral("o")) return of;
        if(code == QStringLiteral("no")) return !of;
        if(code == QStringLiteral("b") || code == QStringLiteral("c") || code == QStringLiteral("nae")) return cf;
        if(code == QStringLiteral("ae") || code == QStringLiteral("nb") || code == QStringLiteral("nc")) return !cf;
        if(code == QStringLiteral("e") || code == QStringLiteral("z")) return zf;
        if(code == QStringLiteral("ne") || code == QStringLiteral("nz")) return !zf;
        if(code == QStringLiteral("be") || code == QStringLiteral("na")) return cf || zf;
        if(code == QStringLiteral("a") || code == QStringLiteral("nbe")) return !cf && !zf;
        if(code == QStringLiteral("s")) return sf;
        if(code == QStringLiteral("ns")) return !sf;
        if(code == QStringLiteral("p") || code == QStringLiteral("pe")) return pf;
        if(code == QStringLiteral("np") || code == QStringLiteral("po")) return !pf;
        if(code == QStringLiteral("l") || code == QStringLiteral("nge")) return sf != of;
        if(code == QStringLiteral("ge") || code == QStringLiteral("nl")) return sf == of;
        if(code == QStringLiteral("le") || code == QStringLiteral("ng")) return zf || (sf != of);
        if(code == QStringLiteral("g") || code == QStringLiteral("nle")) return !zf && (sf == of);
        return false;
    }

    QString buildFlagsSection(const MnemonicInfo* info, const ConditionalMnemonic & conditional,
                              const REGDUMP_AVX512 & regs, bool haveRegs, bool jumpInstruction,
                              bool jumpTaken)
    {
        QString body;
        if(info && info->effect)
        {
            body += xtr(QStringLiteral("<p><b>تأثير التعليمة على الأعلام:</b> %1</p>")).arg(htmlEscape(xtr(QString::fromUtf8(info->effect))));
        }
        if(conditional.condition)
        {
            body += xtr(QStringLiteral("<p><b>الشرط:</b> %1 — <span class=\"code\" dir=\"ltr\">%2</span></p>"))
                    .arg(htmlEscape(xtr(QString::fromUtf8(conditional.condition->arabic))),
                         htmlEscape(QString::fromLatin1(conditional.condition->condition)));
        }

        if(!haveRegs)
        {
            body += xtr(QStringLiteral("<div class=\"warn\">لا يمكن قراءة حالة المسجلات الآن. أوقف البرنامج (F12) لعرض قيم الأعلام الحقيقية.</div>"));
            return sectionCard(xtr(QStringLiteral("الأعلام (Flags)")), body);
        }

        const auto flags = flagsFromEflags(regs.regcontext.eflags);
        QString badges;
        for(const auto & flag : flags)
            badges += flagBadge(flag) + QStringLiteral(" ");
        body += QStringLiteral("<p>%1</p>").arg(badges);

        QString table = xtr(QStringLiteral("<table><tr><th>العلم</th><th>القيمة</th><th>المعنى</th></tr>"));
        for(const auto & flag : flags)
        {
            table += QStringLiteral("<tr><td><b>%1</b></td><td>%2</td><td>%3</td></tr>")
                     .arg(htmlEscape(flag.name), flag.value ? QStringLiteral("1") : QStringLiteral("0"),
                          htmlEscape(flag.meaning));
        }
        table += QStringLiteral("</table>");
        body += table;

        if(conditional.condition)
        {
            const bool satisfied = jumpInstruction ? jumpTaken : evaluateCondition(conditional.condition, regs.regcontext.eflags);
            if(satisfied)
                body += xtr(QStringLiteral("<div class=\"ok\"><b>حالة الشرط الآن: محقق.</b> %1</div>"))
                        .arg(jumpInstruction ? xtr(QStringLiteral("القفزة ستُنفذ عندما تنفذ هذه التعليمة.")) : xtr(QStringLiteral("التعليمة ستؤدي عملها (تضع 1 في حالة set، أو تنقل القيمة في حالة cmov).")));
            else
                body += xtr(QStringLiteral("<div class=\"warn\"><b>حالة الشرط الآن: غير محقق.</b> %1</div>"))
                        .arg(jumpInstruction ? xtr(QStringLiteral("القفزة لن تُنفذ، وسيكمل التنفيذ إلى التعليمة التالية.")) : xtr(QStringLiteral("التعليمة لن تغيّر الهدف في حالة cmov، وستضع 0 في حالة set.")));
        }
        return sectionCard(xtr(QStringLiteral("الأعلام (Flags)")), body);
    }

    QString buildRegistersSection(const REGDUMP_AVX512 & regs, bool haveRegs)
    {
        if(!haveRegs)
            return sectionCard(xtr(QStringLiteral("المسجلات")),
                               xtr(QStringLiteral("<div class=\"warn\">لا توجد قيم مسجلات متاحة الآن. شغّل البرنامج ثم أوقفه لعرضها.</div>")));

        struct RegisterRow
        {
            const char* name;
            duint value;
            const char* note;
        };
        QVector<RegisterRow> rows;
        rows.append({ "RIP", regs.regcontext.cip, "عنوان التعليمة الحالية" });
        rows.append({ "RSP", regs.regcontext.csp, "قمة المكدس" });
        rows.append({ "RBP", regs.regcontext.cbp, "قاعدة إطار الدالة" });
        rows.append({ "RAX", regs.regcontext.cax, "المركم / قيمة الإرجاع" });
        rows.append({ "RBX", regs.regcontext.cbx, "مسجل عام callee-saved" });
        rows.append({ "RCX", regs.regcontext.ccx, "المعامل الأول (Windows x64)" });
        rows.append({ "RDX", regs.regcontext.cdx, "المعامل الثاني (Windows x64)" });
        rows.append({ "RSI", regs.regcontext.csi, "مؤشر المصدر" });
        rows.append({ "RDI", regs.regcontext.cdi, "مؤشر الهدف" });
#ifdef _WIN64
        rows.append({ "R8", regs.regcontext.r8, "المعامل الثالث (Windows x64)" });
        rows.append({ "R9", regs.regcontext.r9, "المعامل الرابع (Windows x64)" });
        rows.append({ "R10", regs.regcontext.r10, "مسجل مؤقت caller-saved" });
        rows.append({ "R11", regs.regcontext.r11, "مسجل مؤقت caller-saved" });
        rows.append({ "R12", regs.regcontext.r12, "مسجل عام callee-saved" });
        rows.append({ "R13", regs.regcontext.r13, "مسجل عام callee-saved" });
        rows.append({ "R14", regs.regcontext.r14, "مسجل عام callee-saved" });
        rows.append({ "R15", regs.regcontext.r15, "مسجل عام callee-saved" });
#endif

        QString table = xtr(QStringLiteral("<table><tr><th>المسجل</th><th>القيمة</th><th>ملاحظة</th></tr>"));
        for(const auto & row : rows)
        {
            QString valueText = hexAndDecimal(row.value);
            if(row.value != 0 && (DbgMemIsValidReadPtr(row.value) || !moduleNameAt(row.value).isEmpty()))
            {
                const QString preview = previewValueAt(row.value);
                if(!preview.isEmpty())
                    valueText += QStringLiteral("<br><span class=\"muted\">%1</span>").arg(htmlEscape(preview));
            }
            table += QStringLiteral("<tr><td><b>%1</b></td><td>%2</td><td>%3</td></tr>")
                     .arg(QString::fromLatin1(row.name), valueText, htmlEscape(xtr(QString::fromUtf8(row.note))));
        }
        table += QStringLiteral("</table>");
        table += xtr(QStringLiteral("<p class=\"muted\">RAX وRCX وRDX وR8-R11 تسمى caller-saved: يمكن للدالة المستدعاة تغييرها. أما RBX وRBP وRSI وRDI وR12-R15 فهي callee-saved: يجب على الدالة إرجاع قيمها كما كانت.</p>"));
        return sectionCard(xtr(QStringLiteral("المسجلات الحالية")), table);
    }

    QString buildStackSection(const DISASM_INSTR & instr, const REGDUMP_AVX512 & regs, bool haveRegs)
    {
        if(!haveRegs)
            return sectionCard(xtr(QStringLiteral("المكدس (Stack)")),
                               xtr(QStringLiteral("<div class=\"warn\">لا توجد قيم مكدس متاحة الآن.</div>")));

#ifdef _WIN64
        const duint pointerSize = 8;
        const QString pointerName = xtr(QStringLiteral("8 بايت"));
#else
        const duint pointerSize = 4;
        const QString pointerName = xtr(QStringLiteral("4 بايت"));
#endif
        const duint stackPointer = regs.regcontext.csp;
        QString body = xtr(QStringLiteral("<p>مؤشر المكدس الحالي: %1. حجم كل خانة: %2. المكدس ينمو إلى عناوين أقل، لذلك <span class=\"code\">push</span> ينقص RSP و<span class=\"code\">pop</span> يزيده.</p>"))
                       .arg(hexAndDecimal(stackPointer), pointerName);

        QString table = xtr(QStringLiteral("<table><tr><th>العنوان</th><th>القيمة</th><th>تفسير</th></tr>"));
        for(int i = 0; i < 8; i++)
        {
            const duint address = stackPointer + i * pointerSize;
            duint value = 0;
            if(!DbgMemRead(address, &value, pointerSize))
                break;
            QString meaning;
            if(i == 0)
                meaning = xtr(QStringLiteral("قمة المكدس الحالية (يشير إليها RSP)"));
            else
                meaning = xtr(QStringLiteral("العنصر رقم %1 تحت القمة")).arg(i);
            if(address == regs.regcontext.cbp)
                meaning += xtr(QStringLiteral(" — هذه هي قيمة RBP (إطار الدالة)"));
            QString preview;
            if(value != 0 && DbgMemIsValidReadPtr(value))
            {
                const QString label = labelAt(value);
                if(!label.isEmpty())
                    preview = xtr(QStringLiteral("يشير إلى: %1")).arg(label);
                else
                {
                    const QString module = moduleNameAt(value);
                    if(!module.isEmpty())
                        preview = xtr(QStringLiteral("يشير إلى: %1")).arg(module);
                }
            }
            if(!preview.isEmpty())
                meaning += QStringLiteral(" — %1").arg(preview);

            table += QStringLiteral("<tr><td>%1</td><td>%2</td><td>%3</td></tr>")
                     .arg(ToPtrString(address), ToPtrString(value), htmlEscape(meaning));
        }
        table += QStringLiteral("</table>");
        body += table;

        if(normalizeMnemonic(QString::fromLatin1(instr.instruction)) == QStringLiteral("ret"))
            body += xtr(QStringLiteral("<div class=\"ok\">هذه تعليمة <b>ret</b>: القيمة الموجودة عند <span class=\"code\">[rsp]</span> هي عنوان الرجوع الذي ستعود إليه الدالة.</div>"));
        else
            body += xtr(QStringLiteral("<p class=\"muted\">إذا كانت التعليمة الحالية <span class=\"code\">call</span> فسيُدفع عنوان الرجوع إلى المكدس تلقائيًا قبل تنفيذ الدالة. وإذا كانت <span class=\"code\">ret</span> فسيُسحب عنوان الرجوع من القمة.</p>"));
        return sectionCard(xtr(QStringLiteral("المكدس (Stack)")), body);
    }

    bool argumentValue(int index, bool insideFunction, const REGDUMP_AVX512 & regs, duint & value)
    {
#ifdef _WIN64
        if(index == 0)
        {
            value = regs.regcontext.ccx;
            return true;
        }
        if(index == 1)
        {
            value = regs.regcontext.cdx;
            return true;
        }
        if(index == 2)
        {
            value = regs.regcontext.r8;
            return true;
        }
        if(index == 3)
        {
            value = regs.regcontext.r9;
            return true;
        }
        const duint offset = (insideFunction ? 0x28 : 0x20) + static_cast<duint>(index - 4) * 8;
        return DbgMemRead(regs.regcontext.csp + offset, &value, 8);
#else
        const duint offset = (insideFunction ? 4 : 0) + static_cast<duint>(index) * 4;
        duint raw = 0;
        if(!DbgMemRead(regs.regcontext.csp + offset, &raw, 4))
            return false;
        value = raw;
        return true;
#endif
    }

    QString argumentLocation(int index, bool insideFunction)
    {
#ifdef _WIN64
        switch(index)
        {
        case 0:
            return QStringLiteral("RCX");
        case 1:
            return QStringLiteral("RDX");
        case 2:
            return QStringLiteral("R8");
        case 3:
            return QStringLiteral("R9");
        default:
            break;
        }
        const int offset = (insideFunction ? 0x28 : 0x20) + (index - 4) * 8;
        return QStringLiteral("[rsp+0x%1]").arg(QString::number(offset, 16).toUpper());
#else
        const int offset = (insideFunction ? 4 : 0) + index * 4;
        return QStringLiteral("[esp+0x%1]").arg(QString::number(offset, 16).toUpper());
#endif
    }

    QString interpretArgument(const QString & label, duint value)
    {
        if(value == 0)
            return xtr(QStringLiteral("0 / NULL (لا شيء)"));
        QStringList parts;
        parts << formatValue(value);
        const QString labelAtValue = labelAt(value);
        const QString moduleAtValue = moduleNameAt(value);
        if(!labelAtValue.isEmpty())
            parts << labelAtValue;
        else if(!moduleAtValue.isEmpty())
        {
            duint base = DbgFunctions()->ModBaseFromAddr(value);
            parts << QStringLiteral("%1+0x%2").arg(moduleAtValue, QString::number(value - base, 16).toUpper());
        }
        const QString stringValue = readableStringAt(value);
        if(!stringValue.isEmpty() && stringValue.size() >= 2)
        {
            QString trimmed = stringValue;
            if(trimmed.size() > 80)
                trimmed = trimmed.left(80) + QStringLiteral("...");
            parts << xtr(QStringLiteral("نص: \"%1\"")).arg(trimmed);
        }
        else if(label.contains(QStringLiteral("dw")) && value < 0x100000)
        {
            parts << xtr(QStringLiteral("القيمة العشرية: %1")).arg(QString::number(value));
        }
        return parts.join(QStringLiteral(" — "));
    }

    QString buildApiSection(const ApiInfo* api, const QString & apiName, duint target, bool insideFunction,
                            const REGDUMP_AVX512 & regs, bool haveRegs, bool isCall)
    {
        QString body;
        if(api)
        {
            body += xtr(QStringLiteral("<p><b>الدالة:</b> %1 — %2</p>"))
                    .arg(codeText(apiName), htmlEscape(xtr(QString::fromUtf8(api->title))));
            body += xtr(QStringLiteral("<p><b>التوقيع (Signature):</b></p><pre dir=\"ltr\" style=\"white-space:pre-wrap;\">%1</pre>"))
                    .arg(htmlEscape(xtr(QString::fromUtf8(api->signature))));

            const QStringList parameters = xtr(QString::fromUtf8(api->parameters)).split(QLatin1Char('|'));
            if(!parameters.isEmpty())
            {
                body += xtr(QStringLiteral("<h3>المعاملات وقيمها الآن</h3>"));
                body += xtr(QStringLiteral("<table><tr><th>#</th><th>المعامل</th><th>المكان</th><th>القيمة الحالية</th></tr>"));
                const int count = std::min(parameters.size(), 10);
                for(int i = 0; i < count; i++)
                {
                    QString parameter = parameters.at(i).trimmed();
                    QString description;
                    const int separator = parameter.indexOf(QLatin1Char(':'));
                    if(separator >= 0)
                    {
                        description = parameter.mid(separator + 1).trimmed();
                        parameter = parameter.left(separator).trimmed();
                    }
                    QString valueText = xtr(QStringLiteral("غير متاحة"));
                    if(haveRegs)
                    {
                        duint value = 0;
                        if(argumentValue(i, insideFunction, regs, value))
                            valueText = htmlEscape(interpretArgument(parameter, value));
                    }
                    body += QStringLiteral("<tr><td>%1</td><td><b>%2</b><br><span class=\"muted\">%3</span></td><td>%4</td><td>%5</td></tr>")
                            .arg(QString::number(i + 1), codeText(parameter), htmlEscape(description), codeText(argumentLocation(i, insideFunction)), valueText);
                }
                body += QStringLiteral("</table>");
            }

            body += xtr(QStringLiteral("<p><b>القيمة المُرجعة:</b> %1</p>")).arg(htmlEscape(xtr(QString::fromUtf8(api->returns))));
            if(api->notes && api->notes[0])
                body += xtr(QStringLiteral("<div class=\"ok\"><b>ملاحظة للمبتدئ:</b> %1</div>")).arg(htmlEscape(xtr(QString::fromUtf8(api->notes))));
        }
        else
        {
            body += xtr(QStringLiteral("<p>هذه الدالة غير موجودة في قاعدة الشرح المدمجة، لكن يمكنك تحليل معاملاتها من المسجلات.</p>"));
            if(!apiName.isEmpty())
                body += xtr(QStringLiteral("<p><b>اسم الهدف من رموز البرنامج:</b> %1</p>")).arg(codeText(apiName));
            else if(target != 0)
                body += xtr(QStringLiteral("<p><b>عنوان الهدف:</b> %1</p>")).arg(htmlEscape(describeAddress(target)));

            body += xtr(QStringLiteral("<h3>أول أربعة معاملات محتملة</h3>"));
            body += xtr(QStringLiteral("<table><tr><th>#</th><th>المكان</th><th>القيمة الحالية</th></tr>"));
            if(haveRegs)
            {
                for(int i = 0; i < 6; i++)
                {
                    duint value = 0;
                    QString valueText = xtr(QStringLiteral("غير متاحة"));
                    if(argumentValue(i, insideFunction, regs, value))
                        valueText = htmlEscape(interpretArgument(QString(), value));
                    body += QStringLiteral("<tr><td>%1</td><td>%2</td><td>%3</td></tr>")
                            .arg(QString::number(i + 1), codeText(argumentLocation(i, insideFunction)), valueText);
                }
            }
            body += QStringLiteral("</table>");
        }

#ifdef _WIN64
        if(isCall)
        {
            body += xtr(QStringLiteral("<div class=\"warn\"><b>اصطلاح الاستدعاء في Windows x64:</b> أول 4 معاملات في RCX وRDX وR8 وR9، والمعاملات التالية على المكدس بدءًا من <span class=\"code\">[rsp+0x20]</span> قبل تنفيذ call. يجب على المتصل حجز 32 بايت مساحة ظل (Shadow Space) قبل الاستدعاء.</div>"));
        }
        else if(insideFunction)
        {
            body += xtr(QStringLiteral("<div class=\"ok\"><b>أنت داخل الدالة:</b> عنوان الرجوع موجود على <span class=\"code\">[rsp]</span>، والمعامل الخامس يبدأ من <span class=\"code\">[rsp+0x28]</span>.</div>"));
        }
#else
        if(isCall)
            body += xtr(QStringLiteral("<div class=\"warn\"><b>اصطلاح الاستدعاء في x86:</b> جميع المعاملات على المكدس؛ المعامل الأول على <span class=\"code\">[esp]</span> قبل call، و<span class=\"code\">[esp+4]</span> بعد دخول الدالة بسبب عنوان الرجوع.</div>"));
#endif
        return sectionCard(xtr(QStringLiteral("دالة Windows API")), body);
    }
}

void BeginnerGuideView::updateExplanation()
{
    if(!mExplain)
        return;
    if(!DbgIsDebugging())
    {
        setGuideHtml(mExplain, buildWelcomeHtml(xtr(QStringLiteral("لا توجد عملية قيد التصحيح. افتح ملفًا وشغّله ثم أوقفه لرؤية الشرح."))));
        return;
    }
    if(mAddress == 0)
        mAddress = DbgValFromString("cip");

    DISASM_INSTR instr = {};
    DbgDisasmAt(mAddress, &instr);
    const QString fullInstruction = QString::fromUtf8(instr.instruction).trimmed();
    if(fullInstruction.isEmpty() || fullInstruction == QStringLiteral("???"))
    {
        QString html = QStringLiteral("<!DOCTYPE html><html><head><meta charset=\"utf-8\">") + pageStyle() + QStringLiteral("</head><body><div class=\"rtl\">");
        html += xtr(QStringLiteral("<div class=\"card warn\"><h2>لا توجد تعليمة قابلة للقراءة هنا</h2><p>العنوان الحالي: %1. قد يكون في منطقة بيانات أو أن الذاكرة غير قابلة للقراءة.</p></div>"))
                .arg(htmlEscape(describeAddress(mAddress)));
        html += QStringLiteral("</div></body></html>");
        setGuideHtml(mExplain, html);
        mExplain->verticalScrollBar()->setValue(0);
        return;
    }

    BASIC_INSTRUCTION_INFO basic = {};
    DbgDisasmFastAt(mAddress, &basic);

    REGDUMP_AVX512 regs = {};
    const bool haveRegs = DbgGetRegDumpEx(&regs, sizeof(regs));

    const QString mnemonic = normalizeMnemonic(fullInstruction);
    const MnemonicInfo* info = findMnemonicInfoSmart(mnemonic);
    const ConditionalMnemonic conditional = parseConditionalMnemonic(mnemonic);

    QString title;
    QString meaning;
    QString effect;
    QString example;
    QString tip;

    if(info)
    {
        title = xtr(QString::fromUtf8(info->title));
        meaning = xtr(QString::fromUtf8(info->meaning));
        effect = xtr(QString::fromUtf8(info->effect));
        example = xtr(QString::fromUtf8(info->example));
        tip = xtr(QString::fromUtf8(info->tip));
    }
    else if(conditional.condition)
    {
        const QString conditionArabic = xtr(QString::fromUtf8(conditional.condition->arabic));
        const QString conditionCode = QString::fromLatin1(conditional.condition->condition);
        if(conditional.prefix == QStringLiteral("j"))
        {
            title = xtr(QStringLiteral("قفزة شرطية"));
            meaning = xtr(QStringLiteral("تفحص الأعلام ثم تقفز إلى العنوان المحدد فقط إذا تحقق الشرط: %1 (%2). إذا لم يتحقق الشرط يكمل التنفيذ إلى التعليمة التالية.")).arg(conditionArabic, conditionCode);
            effect = xtr(QStringLiteral("لا تغيّر الأعلام؛ تقرأ حالة الأعلام التي ضبطتها تعليمة cmp أو test أو عملية سابقة."));
            example = QStringLiteral("%1 0x401000\n%1 short loc_401020").arg(mnemonic);
            tip = xtr(QStringLiteral("انظر إلى قسم الأعلام بالأسفل: ستجد هل الشرط محقق الآن أم لا."));
        }
        else if(conditional.prefix == QStringLiteral("set"))
        {
            title = xtr(QStringLiteral("تعيين بايت حسب شرط"));
            meaning = xtr(QStringLiteral("تضع القيمة 1 في بايت الهدف إذا تحقق الشرط: %1 (%2)، أو 0 إذا لم يتحقق. تستخدم لتحويل نتيجة مقارنة إلى قيمة منطقية.")).arg(conditionArabic, conditionCode);
            effect = xtr(QStringLiteral("لا تغيّر الأعلام؛ تقرأها فقط."));
            example = QStringLiteral("%1 al").arg(mnemonic);
            tip = xtr(QStringLiteral("بعدها غالبًا test al, al أو movzx eax, al لاستخدام النتيجة كقيمة منطقية."));
        }
        else
        {
            title = xtr(QStringLiteral("نقل شرطي"));
            meaning = xtr(QStringLiteral("تنقل القيمة من المصدر إلى الهدف إذا تحقق الشرط: %1 (%2)، وإلا تترك الهدف كما هو. تستخدم لتفادي القفزات القصيرة.")).arg(conditionArabic, conditionCode);
            effect = xtr(QStringLiteral("لا تغيّر الأعلام؛ تقرأها فقط."));
            example = QStringLiteral("%1 rax, rbx").arg(mnemonic);
            tip = xtr(QStringLiteral("المترجمات تستخدم cmov في الكود المُحسّن بدل القفزات، فلا تظن أنها تنقل دائمًا."));
        }
    }
    else
    {
        title = xtr(QStringLiteral("تعليمة ")) + mnemonic;
        QString category = xtr(QStringLiteral("تعليمة عامة في المعالج"));
        if(mnemonic.startsWith(QStringLiteral("f")) && mnemonic.size() > 1 && mnemonic != QStringLiteral("fs") && mnemonic != QStringLiteral("fwait"))
            category = xtr(QStringLiteral("تعليمة من عائلة الفاصلة العائمة x87"));
        else if(mnemonic.startsWith(QLatin1Char('v')) && mnemonic.size() > 1)
            category = xtr(QStringLiteral("تعليمة من عائلة AVX/المتجهات"));
        else if(mnemonic.startsWith(QStringLiteral("k")) && mnemonic.size() > 1)
            category = xtr(QStringLiteral("تعليمة من عائلة AVX-512 Mask"));
        meaning = xtr(QStringLiteral("هذه التعليمة (%1) غير موجودة في قاعدة الشرح العربي المدمجة. تصنيفها: %2. يمكنك مراجعة المرجع التقني الإنجليزي بالأسفل، أو فتح تبويب «تعلّم الأساسيات» لفهم نوعها.")).arg(mnemonic, category);
        example = fullInstruction;
        tip = xtr(QStringLiteral("إذا كانت التعليمة غريبة، فقد تكون تعليمة معالج حديثة أو تعليمة مشفرة/مولدة آليًا. راجع المرجع الإنجليزي ولا تخف: غالبًا هي عملية بسيطة على مسجلات أو ذاكرة."));
    }

    QString html;
    html += QStringLiteral("<!DOCTYPE html><html><head><meta charset=\"utf-8\">");
    html += pageStyle();
    html += QStringLiteral("</head><body><div class=\"rtl\">");

    const QString bytes = instructionBytes(mAddress, instr.instr_size);
    QString location = describeAddress(mAddress);
    html += xtr(QStringLiteral(
                    "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"14\" bgcolor=\"#24101e\" style=\"background-color:#24101e;\">"
                    "<tr><td class=\"hero\">"
                    "<h1>%1</h1>"
                    "<p><span class=\"code\" dir=\"ltr\">%2</span></p>"
                    "<p>العنوان: %3 &nbsp;|&nbsp; الحجم: %4 بايت</p>"
                    "%5"
                    "<p class=\"credit\">شرح المبتدئين — S4udiRoot</p>"
                    "</td></tr></table>"))
            .arg(htmlEscape(title), htmlEscape(fullInstruction), htmlEscape(location), QString::number(instr.instr_size),
                 bytes.isEmpty() ? QString() : xtr(QStringLiteral("<p>البايتات: <span class=\"code\" dir=\"ltr\">%1</span></p>")).arg(htmlEscape(bytes)));

    if(Bridge::getBridge()->mIsRunning)
    {
        html += xtr(QStringLiteral("<div class=\"card warn\"><b>البرنامج يعمل الآن.</b> القيم المعروضة قد تكون قديمة أو غير متاحة. اضغط <b>F12</b> لإيقاف التنفيذ مؤقتًا ثم أعد التحديد لعرض شرح دقيق.</div>"));
    }

    QString explanationBody = QStringLiteral("<h3>%1</h3><p>%2</p>").arg(htmlEscape(title), htmlEscape(meaning));
    if(!effect.isEmpty())
        explanationBody += xtr(QStringLiteral("<p><b>تأثير الأعلام/المكدس:</b> %1</p>")).arg(htmlEscape(effect));
    if(!example.isEmpty())
        explanationBody += xtr(QStringLiteral("<p><b>أمثلة:</b></p><pre dir=\"ltr\" style=\"white-space:pre-wrap;\">%1</pre>")).arg(htmlEscape(example));
    if(!tip.isEmpty())
        explanationBody += xtr(QStringLiteral("<div class=\"ok\"><b>نصيحة للمبتدئ:</b> %1</div>")).arg(htmlEscape(tip));
    html += sectionCard(xtr(QStringLiteral("ما معنى هذه التعليمة؟")), explanationBody);

    const bool isCall = mnemonic.startsWith(QStringLiteral("call"));
    duint target = 0;
    if(basic.branch)
        target = basic.addr;
    if(target == 0 && instr.argcount > 0)
        target = (instr.arg[0].type == arg_memory) ? instr.arg[0].memvalue : instr.arg[0].value;
    QString targetName;
    if(target != 0)
    {
        targetName = labelAt(target);
        if(targetName.isEmpty())
            targetName = commentAt(target);
    }
    const ApiInfo* api = findApiInfo(targetName);
    const QString hereLabel = labelAt(mAddress);
    const ApiInfo* hereApi = findApiInfo(hereLabel);
    const bool insideApi = hereApi != nullptr;
    if(!api && hereApi)
        api = hereApi;
    const QString apiDisplayName = insideApi ? hereLabel : targetName;

    if(instr.type == instr_branch)
    {
        QString branchBody;
        branchBody += xtr(QStringLiteral("<p>هذه التعليمة تغيّر مسار التنفيذ. العنوان التالي بعد التنفيذ سيكون إما التعليمة التالية أو عنوان الهدف.</p>"));
        if(target != 0)
            branchBody += xtr(QStringLiteral("<p><b>عنوان الهدف:</b> %1</p>")).arg(htmlEscape(describeAddress(target)));
        if(conditional.prefix == QStringLiteral("j") && conditional.condition)
        {
            const bool taken = DbgIsJumpGoingToExecute(mAddress);
            branchBody += xtr(QStringLiteral("<p><b>الشرط:</b> %1 (%2)</p>"))
                          .arg(htmlEscape(xtr(QString::fromUtf8(conditional.condition->arabic))),
                               codeText(QString::fromLatin1(conditional.condition->condition)));
            branchBody += taken
                          ? xtr(QStringLiteral("<div class=\"ok\"><b>النتيجة الآن:</b> القفزة ستُنفذ (الشرط محقق).</div>"))
                          : xtr(QStringLiteral("<div class=\"warn\"><b>النتيجة الآن:</b> القفزة لن تُنفذ (الشرط غير محقق).</div>"));
        }
        else if(isCall)
        {
            branchBody += xtr(QStringLiteral("<div class=\"ok\">هذا <b>استدعاء دالة</b>: سيدفع المعالج عنوان التعليمة التالية إلى المكدس ثم يقفز. عند انتهاء الدالة تعيد <span class=\"code\">ret</span> التنفيذ إلى التعليمة التالية.</div>"));
        }
        else
        {
            branchBody += xtr(QStringLiteral("<div class=\"ok\">هذه <b>قفزة غير شرطية</b>: التنفيذ سينتقل إلى الهدف مباشرة دون حفظ عنوان رجوع.</div>"));
        }
        html += sectionCard(xtr(QStringLiteral("مسار التنفيذ")), branchBody);
    }

    html += buildOperandSection(instr, basic, regs, haveRegs);

    if(isCall || insideApi || api)
        html += buildApiSection(api, apiDisplayName, target, insideApi, regs, haveRegs, isCall);
    else if(instr.type == instr_branch && api)
        html += buildApiSection(api, apiDisplayName, target, false, regs, haveRegs, false);

    const bool conditionalJump = conditional.prefix == QStringLiteral("j");
    const bool jumpTaken = conditionalJump ? DbgIsJumpGoingToExecute(mAddress) : false;
    html += buildFlagsSection(info, conditional, regs, haveRegs, conditionalJump, jumpTaken);
    html += buildRegistersSection(regs, haveRegs);
    html += buildStackSection(instr, regs, haveRegs);

    const QString brief = briefDescription(mnemonic);
    const QString technical = technicalDescription(mnemonic, 2400);
    if(!brief.isEmpty() || !technical.isEmpty())
    {
        QString referenceBody;
        if(!brief.isEmpty())
            referenceBody += xtr(QStringLiteral("<p><b>الوصف المختصر من قاعدة بيانات x64dbg:</b> <span dir=\"ltr\">%1</span></p>")).arg(htmlEscape(brief));
        if(!technical.isEmpty())
            referenceBody += xtr(QStringLiteral("<p class=\"muted\">هذا المرجع بالإنجليزية ومأخوذ من ملف <span class=\"code\">bin/mnemdb.json</span>. استخدمه للتفاصيل الرسمية بعد فهم الشرح العربي.</p><pre dir=\"ltr\">%1</pre>")).arg(htmlEscape(technical));
        html += sectionCard(xtr(QStringLiteral("المرجع التقني (Technical Reference)")), referenceBody);
    }

    html += xtr(QStringLiteral(
                    "<div class=\"card muted\">"
                    "<p><b>تذكير:</b> الأعلام والقيم تتغير مع كل تعليمة. استخدم <b>F7</b> للدخول في الدوال و<b>F8</b> لتجاوزها، وراقب هذا التبويب بعد كل خطوة.</p>"
                    "<p>هذه الإضافة من تطوير <b>S4udiRoot</b> — الشرح العربي تعليمي مبسط، وليس بديلًا عن وثائق Intel الرسمية.</p>"
                    "</div>"));

    html += QStringLiteral("</div></body></html>");
    setGuideHtml(mExplain, html);
    mExplain->verticalScrollBar()->setValue(0);
}

QString BeginnerGuideView::buildBasicsHtml()
{
    mBasicsReady = true;
    return xtr(QString::fromUtf8(R"GUIDE(<!DOCTYPE html>
<html><head><meta charset="utf-8">
<style>
body { font-family: 'Segoe UI', 'Tahoma', sans-serif; font-size: 10pt; color: #e8eaf0; background: #121419; }
.rtl { direction: rtl; text-align: right; }
.hero { color: #ffffff; }
.hero h1 { margin: 0 0 6px 0; font-size: 20pt; color: #ffffff; }
.hero p { margin: 4px 0; color: #f2cfe0; }
.credit { color: #ff9ecf; font-weight: bold; }
.card { background: #1b1e26; border: 1px solid #2f3542; border-radius: 8px; padding: 12px 16px; margin-top: 10px; }
.card h2 { color: #ff8ac4; font-size: 14pt; margin: 0 0 8px 0; }
.card h3 { color: #ffb8dd; font-size: 11pt; margin: 12px 0 4px 0; }
.muted { color: #9aa3b2; }
.code { font-family: 'Consolas', 'Courier New', monospace; background: #2a303c; color: #ffb8dd; padding: 1px 4px; border-radius: 3px; }
.value { font-family: 'Consolas', 'Courier New', monospace; color: #7ee2a8; font-weight: bold; }
.warn { background: #3a2a14; border: 1px solid #a87433; border-radius: 6px; padding: 8px 12px; }
.ok { background: #123528; border: 1px solid #2f7d5c; border-radius: 6px; padding: 8px 12px; }
.card table { border-collapse: collapse; width: 100%; margin-top: 6px; }
.card th { background: #262b36; color: #ffc2e0; padding: 6px; border: 1px solid #3a4150; }
.card td { padding: 6px; border: 1px solid #333a47; vertical-align: top; }
pre { font-family: 'Consolas', 'Courier New', monospace; font-size: 9pt; background: #101217; border: 1px solid #2c313c; color: #d7dbe4; padding: 8px; direction: ltr; text-align: left; }
ul, ol { margin: 4px 0 4px 0; padding-right: 22px; }
</style></head>
<body><div class="rtl">
<table width="100%" cellspacing="0" cellpadding="14" bgcolor="#24101e" style="background-color:#24101e;">
<tr><td class="hero">
<h1>تعلّم أساسيات لغة التجميع من الصفر</h1>
<p>صفحة تعليمية كاملة للمبتدئ: المسجلات، الأعلام، المكدس، قراءة التعليمات، وفهم البرامج داخل x64dbg.</p>
<p class="credit">إعداد وتصميم: S4udiRoot &middot; بمشاركة S4udiHacker</p>
</td></tr></table>

<div class="card">
<h2>ما هي لغة التجميع؟</h2>
<p>لغة التجميع (Assembly) هي أقرب لغة يفهمها الإنسان إلى لغة الآلة. كل تعليمة مثل <span class="code">mov</span> أو <span class="code">add</span> تُنفَّذ مباشرة على المعالج، وتقوم بعملية صغيرة جدًا: نقل قيمة، جمع رقمين، مقارنة، أو القفز إلى مكان آخر.</p>
<p>عندما تكتب برنامجًا بلغة C أو C++، يحوّله المترجم (Compiler) إلى تعليمات تجميع. وعندما تفتح برنامجًا في x64dbg فأنت ترى هذه التعليمات. فهمها يسمح لك بمعرفة ماذا يفعل البرنامج فعلًا، وليس فقط ما يقوله صانعه.</p>
<div class="ok"><b>قاعدة ذهبية:</b> لا تحفظ التعليمات كلها. افهم ثلاثة أشياء فقط: أين تذهب القيمة؟ ماذا يحدث للأعلام؟ وماذا يحدث للمكدس؟ بعدها ستفهم معظم الكود.</div>
</div>

<div class="card">
<h2>خريطة الصفحة</h2>
<ol>
<li>أول جلسة مع x64dbg</li>
<li>المسجلات (Registers)</li>
<li>الأعلام (Flags)</li>
<li>المكدس (Stack)</li>
<li>اصطلاحات استدعاء الدوال</li>
<li>كيف تقرأ تعليمة؟</li>
<li>أشهر التعليمات ومعانيها</li>
<li>التحكم في مسار البرنامج</li>
<li>أنماط ستراها كثيرًا</li>
<li>نصائح للتحليل والسلامة</li>
<li>الاختصارات والمصطلحات</li>
</ol>
</div>

<div class="card">
<h2>1. أول جلسة مع x64dbg</h2>
<p>افتح x64dbg ثم اختر <b>File &gt; Open</b> وحدد ملفًا تنفيذيًا. سيتوقف البرنامج عند نقطة البداية (Entry Point). الواجهة الرئيسية تحتوي على:</p>
<table>
<tr><th>النافذة</th><th>ماذا تعرض؟</th></tr>
<tr><td><b>Disassembly</b></td><td>تعليمات البرنامج وعناوينها. هذا هو المكان الذي تقرأ فيه الكود.</td></tr>
<tr><td><b>Registers</b></td><td>قيم المسجلات الحالية، وتتحدث بعد كل خطوة.</td></tr>
<tr><td><b>Stack</b></td><td>قيم المكدس: المتغيرات المحلية وعناوين الرجوع.</td></tr>
<tr><td><b>Dump</b></td><td>ذاكرة البرنامج. يمكنك النظر إلى النصوص والبيانات والهياكل.</td></tr>
<tr><td><b>Log</b></td><td>سجل الأحداث ورسائل النظام.</td></tr>
</table>
<p>أهم أزرار البداية: <b>F9</b> تشغيل، <b>F2</b> نقطة توقف، <b>F7</b> خطوة داخل الدالة، <b>F8</b> خطوة فوق الدالة، <b>F12</b> إيقاف مؤقت.</p>
<p>افتح تبويب <b>Beginner Guide</b> واختر أي تعليمة؛ ستحصل على شرحها فورًا. هذا هو أسرع طريقة للتعلم أثناء العمل.</p>
</div>

<div class="card">
<h2>2. المسجلات (Registers)</h2>
<p>المسجل هو مكان تخزين صغير جدًا داخل المعالج، أسرع من الذاكرة. في المعمارية x64 توجد مسجلات عامة بحجم 64-بت، ويمكن استخدام الجزء السفلي منها بأحجام أصغر.</p>
<table>
<tr><th>المسجل</th><th>وظيفته الأساسية</th></tr>
<tr><td><span class="code">RAX</span></td><td>المركم (Accumulator). تُعاد فيه قيمة الدوال غالبًا، ويُستخدم في الحساب والضرب والقسمة.</td></tr>
<tr><td><span class="code">RBX</span></td><td>مسجل عام، كثيرًا ما يحتفظ بعنوان قاعدة أو قيمة مهمة. من مجموعة callee-saved.</td></tr>
<tr><td><span class="code">RCX</span></td><td>المعامل الأول في Windows x64، ويُستخدم أيضًا كعدّاد حلقات.</td></tr>
<tr><td><span class="code">RDX</span></td><td>المعامل الثاني في Windows x64، ويُستخدم في الضرب والقسمة.</td></tr>
<tr><td><span class="code">RSI</span></td><td>مؤشر المصدر في عمليات النصوص والذاكرة.</td></tr>
<tr><td><span class="code">RDI</span></td><td>مؤشر الهدف في عمليات النصوص والذاكرة.</td></tr>
<tr><td><span class="code">RBP</span></td><td>مؤشر إطار الدالة. يُستخدم للوصول إلى المتغيرات المحلية والمعاملات.</td></tr>
<tr><td><span class="code">RSP</span></td><td>مؤشر المكدس. يشير إلى قمة المكدس الحالية.</td></tr>
<tr><td><span class="code">RIP</span></td><td>مؤشر التعليمة: عنوان التعليمة التالية التي سينفذها المعالج.</td></tr>
<tr><td><span class="code">R8 - R15</span></td><td>مسجلات عامة إضافية. R8 وR9 هما المعاملان الثالث والرابع في Windows x64.</td></tr>
<tr><td><span class="code">XMM0 - XMM15</span></td><td>مسجلات SIMD بحجم 128-بت، تستخدم للأرقام العشرية والعمليات المتجهية.</td></tr>
</table>

<h3>المسجل الواحد له عدة أحجام</h3>
<p>مثال RAX:</p>
<table>
<tr><th>الاسم</th><th>الحجم</th><th>ملاحظة</th></tr>
<tr><td><span class="code">RAX</span></td><td>64-بت</td><td>المسجل كاملًا.</td></tr>
<tr><td><span class="code">EAX</span></td><td>32-بت</td><td>الجزء السفلي. الكتابة فيه تصفّر الجزء الأعلى من RAX تلقائيًا.</td></tr>
<tr><td><span class="code">AX</span></td><td>16-بت</td><td>الجزء السفلي. لا تصفّر الباقي.</td></tr>
<tr><td><span class="code">AL</span></td><td>8-بت</td><td>أدنى بايت.</td></tr>
<tr><td><span class="code">AH</span></td><td>8-بت</td><td>البايت الثاني (البتات 8-15).</td></tr>
</table>
<div class="warn"><b>انتبه:</b> <span class="code">mov eax, 1</span> يصفّر الجزء الأعلى من RAX، بينما <span class="code">mov ax, 1</span> يترك الجزء الأعلى كما هو. هذا الفرق يسبب أخطاء كثيرة للمبتدئين.</div>
</div>

<div class="card">
<h2>3. الأعلام (Flags)</h2>
<p>الأعلام بتات خاصة في مسجل RFLAGS. المعالج يضبطها بعد العمليات الحسابية والمنطقية، والتعليمات الشرطية تقرأها لتقرر هل تقفز أم لا.</p>
<table>
<tr><th>العلم</th><th>المعنى</th><th>متى يُستخدم؟</th></tr>
<tr><td><span class="code">CF</span></td><td>Carry Flag: حمل أو استلاف.</td><td>المقارنة بدون إشارة:jb / ja / jbe / jae.</td></tr>
<tr><td><span class="code">ZF</span></td><td>Zero Flag: النتيجة صفر أو القيمتان متساويتان.</td><td>je / jne / jz / jnz، وبعد test.</td></tr>
<tr><td><span class="code">SF</span></td><td>Sign Flag: النتيجة سالبة (أعلى بت = 1).</td><td>js / jns والمقارنات ذات الإشارة.</td></tr>
<tr><td><span class="code">OF</span></td><td>Overflow Flag: فائض في العمليات ذات الإشارة.</td><td>jo / jno وjl / jg.</td></tr>
<tr><td><span class="code">PF</span></td><td>Parity Flag: زوجية عدد البتات في أقل بايت.</td><td>jp / jnp، نادرة في الكود العادي.</td></tr>
<tr><td><span class="code">AF</span></td><td>Auxiliary Carry: حمل من البت الرابع.</td><td>عمليات BCD القديمة.</td></tr>
<tr><td><span class="code">DF</span></td><td>Direction Flag: اتجاه عمليات النصوص.</td><td>0 = للأمام، 1 = للخلف.</td></tr>
<tr><td><span class="code">TF</span></td><td>Trap Flag: تنفيذ خطوة واحدة.</td><td>يستخدمه المدقق.</td></tr>
<tr><td><span class="code">IF</span></td><td>Interrupt Flag: السماح بالمقاطعات.</td><td>تتحكم به النواة غالبًا.</td></tr>
</table>
<p>مثال: <span class="code">cmp eax, 5</span> تطرح 5 من EAX وتضبط الأعلام. إذا كان EAX يساوي 5 فإن ZF=1. بعدها <span class="code">je label</span> تقفز لأن ZF=1.</p>
<div class="ok"><b>ملاحظة:</b> <span class="code">test eax, eax</span> ثم <span class="code">jz</span> تعني: إذا كانت EAX صفرًا اقفز. هذه من أكثر العبارات شيوعًا في البرامج.</div>
</div>

<div class="card">
<h2>4. المكدس (Stack)</h2>
<p>المكدس منطقة ذاكرة تُدار بنظام LIFO (آخر ما يدخل أول ما يخرج). ينمو إلى عناوين أقل، وRSP يشير دائمًا إلى قمته.</p>
<table>
<tr><th>التعليمة</th><th>ماذا تفعل؟</th></tr>
<tr><td><span class="code">push rax</span></td><td>RSP = RSP - 8 ثم يُكتب RAX في [RSP].</td></tr>
<tr><td><span class="code">pop rax</span></td><td>يُقرأ RAX من [RSP] ثم RSP = RSP + 8.</td></tr>
<tr><td><span class="code">call func</span></td><td>يدفع عنوان التعليمة التالية ثم يقفز إلى func.</td></tr>
<tr><td><span class="code">ret</span></td><td>يسحب عنوان الرجوع من [RSP] ويقفز إليه.</td></tr>
</table>
<p>في بداية معظم الدوال ترى مقدمة (Prologue) تشبه:</p>
<pre>push rbp
mov rbp, rsp
sub rsp, 0x40</pre>
<p>هذا يحفظ RBP القديم، يجعل RBP يشير إلى إطار الدالة، ثم يحجز 0x40 بايت للمتغيرات المحلية. في نهاية الدالة ترى:</p>
<pre>mov rsp, rbp
pop rbp
ret</pre>
<p>أو ببساطة <span class="code">leave</span> ثم <span class="code">ret</span>.</p>
<div class="warn"><b>مهم:</b> في Windows x64 لا توجد Red Zone كما في Linux. لا تفترض أن المساحة تحت RSP آمنة للاستخدام دون حجز.</div>
</div>

<div class="card">
<h2>5. اصطلاحات استدعاء الدوال</h2>
<h3>Windows x64</h3>
<p>أول أربعة معاملات تُمرر في المسجلات بالترتيب:</p>
<table>
<tr><th>المعامل</th><th>المكان</th></tr>
<tr><td>الأول</td><td><span class="code">RCX</span></td></tr>
<tr><td>الثاني</td><td><span class="code">RDX</span></td></tr>
<tr><td>الثالث</td><td><span class="code">R8</span></td></tr>
<tr><td>الرابع</td><td><span class="code">R9</span></td></tr>
<tr><td>الخامس وما بعده</td><td>على المكدس: [rsp+0x20]، [rsp+0x28]... قبل call.</td></tr>
</table>
<p>قبل الاستدعاء يجب أن يحجز المتصل 32 بايت تسمى <b>Shadow Space</b>، وأن تكون RSP محاذاة إلى 16 بايت. قيمة الإرجاع غالبًا في RAX، والقيم العشرية في XMM0.</p>
<h3>Windows x86</h3>
<p>في 32-بت تُمرر كل المعاملات على المكدس. اصطلاح <b>cdecl</b> يجعل المتصل ينظف المكدس بعد الدالة، بينما <b>stdcall</b> تجعل الدالة نفسها تنظف المكدس (تراها كـ <span class="code">ret 8</span>).</p>
<div class="ok"><b>تطبيق عملي:</b> عندما تتوقف عند <span class="code">call CreateFileW</span>، افتح قسم «دالة Windows API» في تبويب الشرح؛ سيعرض لك RCX وRDX وR8 وR9 وقيم المكدس، ويشرح أي معامل هو اسم الملف وأيها الصلاحيات.</div>
</div>

<div class="card">
<h2>6. كيف تقرأ تعليمة؟</h2>
<p>خذ المثال:</p>
<pre>mov dword ptr [rbp-8], eax</pre>
<p>اقرأه من اليسار إلى اليمين:</p>
<ol>
<li><b>mov</b>: انسخ.</li>
<li><b>dword ptr</b>: الحجم 32-بت (4 بايت).</li>
<li><b>[rbp-8]</b>: العنوان الموجود في RBP ناقص 8. هذا غالبًا متغير محلي.</li>
<li><b>eax</b>: القيمة المصدر.</li>
</ol>
<p>النتيجة: خزّن قيمة EAX في المتغير المحلي الموجود عند RBP-8.</p>
<h3>أحجام الذاكرة</h3>
<table>
<tr><th>الكتابة</th><th>الحجم</th></tr>
<tr><td><span class="code">byte ptr</span></td><td>1 بايت</td></tr>
<tr><td><span class="code">word ptr</span></td><td>2 بايت</td></tr>
<tr><td><span class="code">dword ptr</span></td><td>4 بايت</td></tr>
<tr><td><span class="code">qword ptr</span></td><td>8 بايت</td></tr>
<tr><td><span class="code">xmmword ptr</span></td><td>16 بايت</td></tr>
</table>
<h3>أنماط العنونة</h3>
<p><span class="code">[base + index*scale + displacement]</span></p>
<ul>
<li><span class="code">[rax]</span>: اقرأ القيمة التي يشير إليها RAX.</li>
<li><span class="code">[rax+8]</span>: الحقل الثاني في بنية بيانات (إذا كان الحقل الأول 8 بايت).</li>
<li><span class="code">[rax+rcx*4]</span>: عنصر في مصفوفة أعداد 32-بت.</li>
<li><span class="code">[rip+0x1234]</span>: متغير عام أو نص ثابت، نسبة إلى التعليمة الحالية.</li>
</ul>
<div class="warn"><b>الفرق المهم:</b> <span class="code">mov rax, [rbp-8]</span> يقرأ القيمة من الذاكرة. أما <span class="code">lea rax, [rbp-8]</span> فيضع العنوان نفسه في RAX دون قراءة.</div>
</div>

<div class="card">
<h2>7. أشهر التعليمات</h2>
<table>
<tr><th>التعليمة</th><th>المعنى</th><th>مثال</th></tr>
<tr><td><span class="code">mov</span></td><td>نسخ قيمة.</td><td><span class="code">mov eax, 1</span></td></tr>
<tr><td><span class="code">lea</span></td><td>حساب عنوان دون قراءة الذاكرة.</td><td><span class="code">lea rax, [rbp-8]</span></td></tr>
<tr><td><span class="code">add / sub</span></td><td>جمع / طرح.</td><td><span class="code">add rsp, 0x20</span></td></tr>
<tr><td><span class="code">inc / dec</span></td><td>زيادة / إنقاص بمقدار 1.</td><td><span class="code">dec ecx</span></td></tr>
<tr><td><span class="code">and / or / xor</span></td><td>عمليات بتية.</td><td><span class="code">xor eax, eax</span> (تصفير)</td></tr>
<tr><td><span class="code">cmp</span></td><td>مقارنة وضبط الأعلام.</td><td><span class="code">cmp eax, 5</span></td></tr>
<tr><td><span class="code">test</span></td><td>فحص بتات دون حفظ الناتج.</td><td><span class="code">test eax, eax</span></td></tr>
<tr><td><span class="code">jmp</span></td><td>قفزة غير شرطية.</td><td><span class="code">jmp 0x401000</span></td></tr>
<tr><td><span class="code">je / jne</span></td><td>قفزة إذا كان يساوي / لا يساوي.</td><td><span class="code">je loc_401020</span></td></tr>
<tr><td><span class="code">jl / jg</span></td><td>قفزة بالمقارنة ذات الإشارة.</td><td><span class="code">jl loc_401030</span></td></tr>
<tr><td><span class="code">jb / ja</span></td><td>قفزة بالمقارنة بدون إشارة.</td><td><span class="code">jb loc_401040</span></td></tr>
<tr><td><span class="code">call</span></td><td>استدعاء دالة.</td><td><span class="code">call MessageBoxW</span></td></tr>
<tr><td><span class="code">ret</span></td><td>العودة من الدالة.</td><td><span class="code">ret</span></td></tr>
<tr><td><span class="code">push / pop</span></td><td>دفع / سحب من المكدس.</td><td><span class="code">push rbp</span></td></tr>
<tr><td><span class="code">movzx / movsx</span></td><td>نسخ مع توسيع بالأصفار / بالإشارة.</td><td><span class="code">movzx eax, byte ptr [rcx]</span></td></tr>
</table>
<p class="muted">كل تعليمة من هذه ستجد شرحًا عربيًا كاملًا في تبويب «شرح التعليمة الحالية» عند تحديدها.</p>
</div>

<div class="card">
<h2>8. التحكم في مسار البرنامج</h2>
<p>البرنامج ليس خطًا مستقيمًا؛ فيه شروط وحلقات ودوال. الأدوات الأساسية:</p>
<h3>القفزات الشرطية</h3>
<p>تأتي بعد <span class="code">cmp</span> أو <span class="code">test</span>. المترجم يختار نوع القفزة حسب نوع المقارنة:</p>
<table>
<tr><th>المقارنة</th><th>بإشارة (signed)</th><th>بدون إشارة (unsigned)</th></tr>
<tr><td>يساوي</td><td>je / jz</td><td>je / jz</td></tr>
<tr><td>لا يساوي</td><td>jne / jnz</td><td>jne / jnz</td></tr>
<tr><td>أصغر</td><td>jl</td><td>jb</td></tr>
<tr><td>أصغر أو يساوي</td><td>jle</td><td>jbe</td></tr>
<tr><td>أكبر</td><td>jg</td><td>ja</td></tr>
<tr><td>أكبر أو يساوي</td><td>jge</td><td>jae</td></tr>
</table>
<div class="warn"><b>خطأ شائع:</b> استخدام jl مع أرقام بدون إشارة، أو jb مع أرقام سالبة. النتيجة تكون معاكسة. حدد نوع البيانات أولًا: هل هي أعداد صحيحة موجبة/سالبة أم عناوين وأحجام؟</div>
<h3>الحلقات</h3>
<p>غالبًا تبدأ بعدّاد، ثم مقارنة، ثم قفزة للخلف:</p>
<pre>xor ecx, ecx          ; ecx = 0
loop_start:
    mov eax, [rdx+rcx*4]
    add ecx, 1
    cmp ecx, 10
    jl loop_start</pre>
<p>هذه حلقة تعالج 10 عناصر من مصفوفة أعداد 32-بت.</p>
<h3>الدوال</h3>
<p><span class="code">call</span> تدفع عنوان الرجوع وتقفز. <span class="code">ret</span> تعود. إذا أردت متابعة ما بعد الدالة دون الدخول إليها استخدم <b>F8</b>؛ وللدخول إليها استخدم <b>F7</b>.</p>
</div>

<div class="card">
<h2>9. أنماط ستراها كثيرًا</h2>
<table>
<tr><th>النمط</th><th>ماذا يعني؟</th></tr>
<tr><td><span class="code">xor eax, eax</span></td><td>تصفير EAX/RAX. ليست تشفيرًا وليست مقارنة.</td></tr>
<tr><td><span class="code">test eax, eax</span> + <span class="code">jz</span></td><td>إذا كانت القيمة صفرًا اقفز (فحص مؤشر أو نجاح دالة).</td></tr>
<tr><td><span class="code">cmp eax, 1</span> + <span class="code">jne</span></td><td>إذا لم تكن النتيجة 1 اقفز (فحص خطأ).</td></tr>
<tr><td><span class="code">mov eax, [rcx]</span></td><td>قراءة أول حقل من بنية يشير إليها RCX. قد تكون vtable لدالة افتراضية.</td></tr>
<tr><td><span class="code">call qword ptr [rax+8]</span></td><td>استدعاء دالة عبر جدول (Virtual Call أو Import).</td></tr>
<tr><td><span class="code">push rbp; mov rbp, rsp</span></td><td>بداية دالة تقليدية.</td></tr>
<tr><td><span class="code">leave; ret</span></td><td>نهاية دالة تقليدية.</td></tr>
<tr><td><span class="code">rep movsb</span></td><td>نسخ نص/ذاكرة. RCX = العدد، RSI = المصدر، RDI = الهدف.</td></tr>
<tr><td><span class="code">sub rsp, 0x20</span></td><td>حجز Shadow Space قبل استدعاء دالة في x64.</td></tr>
<tr><td><span class="code">and rsp, -16</span></td><td>محاذاة المكدس إلى 16 بايت.</td></tr>
</table>
</div>

<div class="card">
<h2>10. نصائح للتحليل</h2>
<ul>
<li><b>ابدأ من الأسماء:</b> دوال Windows API والوحدات (Modules) تعطيك فكرة سريعة عن هدف البرنامج قبل قراءة مئات التعليمات.</li>
<li><b>ضع نقاط توقف على API:</b> مثل CreateFileW وReadFile وInternetOpenW وCreateProcessW. سترى القيم الحقيقية عند الاستدعاء.</li>
<li><b>تابع النصوص:</b> عند رؤية مؤشر إلى نص، انقر بزر الفأرة الأيمن واختر Follow in Dump لرؤية المحتوى.</li>
<li><b>لا تدخل كل الدوال:</b> استخدم F8 لتجاوز الدوال المعروفة، وF7 فقط للدوال التي تريد فهمها.</li>
<li><b>راقب المكدس:</b> كثير من الأخطاء سببها مكدس غير متوازن أو معاملات خاطئة.</li>
<li><b>اقرأ الأعلام:</b> إذا لم تفهم لماذا قفز البرنامج، انظر إلى ZF وCF وSF وOF قبل القفزة.</li>
<li><b>استخدم الرسم البياني:</b> تبويب Graph يعرض مسار التنفيذ بصريًا، وهو أفضل لفهم الحلقات والشروط المعقدة.</li>
<li><b>لا تثق بالكود المشفّر:</b> إذا رأيت بيانات غريبة، ابحث عن حلقة فك تشفير (xor/add/rol) قبل الوصول إلى الكود الحقيقي.</li>
</ul>
</div>

<div class="card">
<h2>11. الاختصارات والمصطلحات</h2>
<h3>اختصارات مفيدة</h3>
<table>
<tr><th>الاختصار</th><th>الوظيفة</th></tr>
<tr><td><span class="code">F2</span></td><td>إضافة/إزالة نقطة توقف.</td></tr>
<tr><td><span class="code">F7</span></td><td>خطوة داخل الدالة (Step Into).</td></tr>
<tr><td><span class="code">F8</span></td><td>خطوة فوق الدالة (Step Over).</td></tr>
<tr><td><span class="code">F9</span></td><td>تشغيل / متابعة.</td></tr>
<tr><td><span class="code">F12</span></td><td>إيقاف مؤقت.</td></tr>
<tr><td><span class="code">Ctrl+Shift+H</span></td><td>فتح دليل المبتدئين.</td></tr>
<tr><td><span class="code">Ctrl+G</span></td><td>الانتقال إلى عنوان أو تعبير.</td></tr>
<tr><td><span class="code">Space</span></td><td>تعديل التعليمة أو البيانات المحددة (Assemble).</td></tr>
</table>
<h3>مصطلحات</h3>
<table>
<tr><th>المصطلح</th><th>المعنى</th></tr>
<tr><td>Register</td><td>مسجل: تخزين صغير داخل المعالج.</td></tr>
<tr><td>Flag</td><td>علم: بت يعبر عن نتيجة عملية.</td></tr>
<tr><td>Stack</td><td>المكدس: ذاكرة LIFO للمتغيرات وعناوين الرجوع.</td></tr>
<tr><td>Heap</td><td>الكومة: ذاكرة ديناميكية تحجزها الدوال مثل malloc/VirtualAlloc.</td></tr>
<tr><td>Pointer</td><td>مؤشر: قيمة تمثل عنوانًا في الذاكرة.</td></tr>
<tr><td>Calling Convention</td><td>اصطلاح الاستدعاء: أين تُمرر المعاملات وكيف تُعاد القيمة.</td></tr>
<tr><td>Prologue / Epilogue</td><td>مقدمة الدالة ونهايتها (حفظ المسجلات وإعداد المكدس).</td></tr>
<tr><td>Breakpoint</td><td>نقطة توقف يضعها المدقق لإيقاف التنفيذ.</td></tr>
<tr><td>API</td><td>دالة يقدمها النظام أو مكتبة، مثل CreateFileW.</td></tr>
<tr><td>IAT</td><td>جدول عناوين الدوال المستوردة من المكتبات.</td></tr>
</table>
</div>

<div class="card ok">
<h2>12. السلامة أولًا</h2>
<p>تحليل البرامج قد يكون خطيرًا. اتبع هذه القواعد:</p>
<ul>
<li>استخدم جهازًا افتراضيًا (VM) لا يحتوي على بياناتك الشخصية.</li>
<li>خذ Snapshot قبل تشغيل أي ملف مشبوه، وارجع إليه بعد الانتهاء.</li>
<li>افصل الشبكة أو استخدم شبكة معزولة عند تحليل برامج تتصل بالإنترنت.</li>
<li>لا تشغّل ملفًا كمستخدم مسؤول (Administrator) إلا إذا كنت تعرف ما تفعله.</li>
<li>احتفظ بنسخة من الملف الأصلي؛ التعديل في x64dbg يغيّر الذاكرة أو الملف.</li>
</ul>
<p>التعلم يحتاج وقتًا. ابدأ ببرامج صغيرة (Hello World ثم الآلات الحاسبة البسيطة) قبل تحليل برامج كبيرة أو محمية.</p>
</div>

<div class="card muted">
<h2>خاتمة</h2>
<p>هذه الصفحة كتبها <b>S4udiRoot</b> لتكون نقطة بداية عربية لمن يفتح x64dbg لأول مرة. استخدم تبويب «شرح التعليمة الحالية» أثناء التصحيح، وارجع إلى هذه الصفحة كلما نسيت مفهومًا.</p>
<p>المراجع التقنية الإنجليزية تأتي من قاعدة بيانات x64dbg المرفقة، بينما الشرح العربي مبسط تعليمي. إذا وجدت خطأً أو تريد إضافة تعليمة أو دالة، يمكنك تعديل قاعدة الشرح في ملفات المصدر.</p>
<p><b>تذكّر:</b> لا أحد يفهم كل التعليمات من أول مرة. الخطوة الصحيحة هي أن تفهم تعليمة واحدة كل يوم، وستتفاجأ بما تستطيع قراءته بعد أسبوعين.</p>
</div>

</div></body></html>)GUIDE"));
}
