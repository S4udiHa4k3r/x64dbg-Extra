// Start page shown over the CPU tab while nothing is being debugged (x64dbg Extra, S4udiRoot).

#include "StartPage.h"
#include "XLang.h"

#include "Configuration.h"
#include "GuideTheme.h"

#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMimeData>
#include <QPainter>
#include <QPushButton>
#include <QRadialGradient>
#include <QScrollArea>
#include <QStyle>
#include <QUrl>
#include <QVBoxLayout>

using namespace GuideTheme;

namespace
{
    QPushButton* actionButton(const QString & text, const QString & tip, QWidget* parent, const char* objectName = "Action")
    {
        auto* button = new QPushButton(text, parent);
        button->setObjectName(QString::fromLatin1(objectName));
        button->setCursor(Qt::PointingHandCursor);
        button->setToolTip(tip);
        button->setMinimumHeight(36);
        return button;
    }

    // Text starts on the right in Arabic and on the left in English.
    Qt::Alignment readingEdge()
    {
        return XLang::isArabic() ? Qt::AlignRight : Qt::AlignLeft;
    }

    QFrame* card(QWidget* parent, const QString & title, QVBoxLayout*& body)
    {
        auto* frame = new QFrame(parent);
        frame->setObjectName(QStringLiteral("Card"));
        body = new QVBoxLayout(frame);
        body->setContentsMargins(18, 14, 18, 16);
        body->setSpacing(8);
        auto* label = new QLabel(title, frame);
        label->setObjectName(QStringLiteral("CardTitle"));
        label->setAlignment(readingEdge() | Qt::AlignVCenter);
        body->addWidget(label);
        return frame;
    }
}

ExtraStartPage::ExtraStartPage(QWidget* host, std::function<QStringList()> recentFiles)
    : QWidget(host), mHost(host), mRecentFiles(std::move(recentFiles))
{
    setObjectName(QStringLiteral("StartPage"));
    setAcceptDrops(true);
    setAttribute(Qt::WA_StyledBackground, false);
    // The page is designed right-to-left for Arabic; mirroring it gives the English layout
    // (Qt mirrors layouts and swaps AlignLeft/AlignRight).
    setLayoutDirection(XLang::isArabic() ? Qt::LeftToRight : Qt::RightToLeft);

    auto* outer = new QHBoxLayout(this);
    outer->setContentsMargins(24, 24, 24, 24);
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setObjectName(QStringLiteral("StartScroll"));
    outer->addWidget(scroll);

    auto* content = new QWidget(scroll);
    content->setObjectName(QStringLiteral("StartContent"));
    scroll->setWidget(content);
    auto* centerRow = new QHBoxLayout(content);
    centerRow->addStretch(1);
    auto* column = new QVBoxLayout();
    column->setSpacing(16);
    centerRow->addLayout(column, 12);
    centerRow->addStretch(1);

    // Header
    auto* header = new QHBoxLayout();
    auto* hide = new QPushButton(QStringLiteral("✕"), content);
    hide->setObjectName(QStringLiteral("Close"));
    hide->setToolTip(tr("Hide the start page until the next session (View → Show start page to turn it off)"));
    hide->setCursor(Qt::PointingHandCursor);
    hide->setFixedSize(30, 30);
    header->addWidget(hide, 0, Qt::AlignTop);
    header->addStretch();
    auto* titleBox = new QVBoxLayout();
    auto* logo = new QLabel(content);
    logo->setObjectName(QStringLiteral("Logo"));
    logo->setAlignment(readingEdge());
    titleBox->addWidget(logo);
    auto* subtitle = new QLabel(xtr(QStringLiteral("مصحح • تحليل برمجيات خبيثة • شرح عربي — by S4udiRoot & S4udiHacker")), content);
    subtitle->setObjectName(QStringLiteral("Subtitle"));
    subtitle->setAlignment(readingEdge());
    titleBox->addWidget(subtitle);
    header->addLayout(titleBox);
    column->addLayout(header);

    // Three cards: start, drop zone, learn (right-to-left order)
    auto* cards = new QHBoxLayout();
    cards->setSpacing(16);

    QVBoxLayout* learnBody = nullptr;
    auto* learnCard = card(content, xtr(QStringLiteral("تعلّم واستكشف")), learnBody);
    auto* guide = actionButton(xtr(QStringLiteral("دليل المبتدئين")), QStringLiteral("Ctrl+Shift+H"), learnCard);
    auto* basics = actionButton(xtr(QStringLiteral("تعلّم الأساسيات من الصفر")), QString(), learnCard);
    auto* analyzer = actionButton(QStringLiteral("Malware Analyzer"), QStringLiteral("Ctrl+Shift+M"), learnCard);
    learnBody->addWidget(guide);
    learnBody->addWidget(basics);
    learnBody->addWidget(analyzer);
    learnBody->addStretch();

    QVBoxLayout* dropBody = nullptr;
    mDropZone = card(content, xtr(QStringLiteral("اسحب ملفًا هنا")), dropBody);
    mDropZone->setObjectName(QStringLiteral("Drop"));
    mDropText = new QLabel(xtr(QStringLiteral("أفلت أي ملف على هذه الصفحة، ثم اختر:\nتشغيله في المصحح، أو فحصه بـ Recon بدون تشغيل.")), mDropZone);
    mDropText->setObjectName(QStringLiteral("Muted"));
    mDropText->setAlignment(Qt::AlignCenter);
    mDropText->setWordWrap(true);
    dropBody->addWidget(mDropText, 1);
    auto* dropButtons = new QHBoxLayout();
    mDropRecon = actionButton(xtr(QStringLiteral("افحص (Recon)")), xtr(QStringLiteral("Identify the file without running it")), mDropZone);
    mDropDebug = actionButton(xtr(QStringLiteral("شغّل في المصحح")), xtr(QStringLiteral("Open the file in the debugger")), mDropZone, "Primary");
    dropButtons->addWidget(mDropRecon);
    dropButtons->addWidget(mDropDebug);
    dropBody->addLayout(dropButtons);
    mDropRecon->setVisible(false);
    mDropDebug->setVisible(false);

    QVBoxLayout* startBody = nullptr;
    auto* startCard = card(content, xtr(QStringLiteral("ابدأ")), startBody);
    auto* open = actionButton(xtr(QStringLiteral("فتح ملف  (F3)")), QStringLiteral("File → Open"), startCard, "Primary");
    auto* attach = actionButton(xtr(QStringLiteral("الارتباط بعملية تعمل  (Alt+A)")), QStringLiteral("File → Attach"), startCard);
    auto* themes = actionButton(xtr(QStringLiteral("تبديل الثيم  (Ctrl+Shift+T)")), QString(), startCard);
    auto* studio = actionButton(xtr(QStringLiteral("استوديو الثيمات")), QStringLiteral("Theme Studio"), startCard);
    startBody->addWidget(open);
    startBody->addWidget(attach);
    startBody->addWidget(themes);
    startBody->addWidget(studio);
    startBody->addStretch();

    cards->addWidget(learnCard, 1);
    cards->addWidget(mDropZone, 1);
    cards->addWidget(startCard, 1);
    column->addLayout(cards);

    // Recent files
    QVBoxLayout* recentBody = nullptr;
    auto* recentCard = card(content, xtr(QStringLiteral("الملفات الأخيرة")), recentBody);
    mRecentBox = new QWidget(recentCard);
    mRecentLayout = new QVBoxLayout(mRecentBox);
    mRecentLayout->setContentsMargins(0, 0, 0, 0);
    mRecentLayout->setSpacing(4);
    recentBody->addWidget(mRecentBox);
    column->addWidget(recentCard);

    auto* safety = new QLabel(xtr(QStringLiteral("حلّل البرامج المشبوهة داخل VM أو Windows Sandbox مع snapshot، وليس على جهازك الأساسي.")), content);
    safety->setObjectName(QStringLiteral("Muted"));
    safety->setAlignment(readingEdge());
    column->addWidget(safety);
    column->addStretch();

    connect(hide, &QPushButton::clicked, this, [this]()
    {
        mDismissed = true;
        updateVisibility();
    });
    connect(open, &QPushButton::clicked, this, &ExtraStartPage::openFileRequested);
    connect(attach, &QPushButton::clicked, this, &ExtraStartPage::attachRequested);
    connect(themes, &QPushButton::clicked, this, &ExtraStartPage::themeSwitcherRequested);
    connect(studio, &QPushButton::clicked, this, &ExtraStartPage::themeStudioRequested);
    connect(guide, &QPushButton::clicked, this, &ExtraStartPage::guideRequested);
    connect(basics, &QPushButton::clicked, this, &ExtraStartPage::basicsRequested);
    connect(analyzer, &QPushButton::clicked, this, &ExtraStartPage::analyzerRequested);
    connect(mDropDebug, &QPushButton::clicked, this, [this]()
    {
        if(!mDroppedPath.isEmpty())
            emit openPathRequested(mDroppedPath);
    });
    connect(mDropRecon, &QPushButton::clicked, this, [this]()
    {
        if(!mDroppedPath.isEmpty())
            emit reconPathRequested(mDroppedPath);
    });
    connect(Config(), &Configuration::colorsUpdated, this, &ExtraStartPage::applyTheme);

    duint enabled = 1;
    if(BridgeSettingGetUint("Gui", "StartPage", &enabled))
        mEnabled = enabled != 0;
    mDebugging = DbgIsDebugging();
    mHost->installEventFilter(this);
    applyTheme();
    refresh();
    updateVisibility();
}

bool ExtraStartPage::pageEnabled() const
{
    return mEnabled;
}

void ExtraStartPage::setPageEnabled(bool enabled)
{
    if(mEnabled == enabled)
        return;
    mEnabled = enabled;
    mDismissed = false;
    BridgeSettingSetUint("Gui", "StartPage", enabled ? 1 : 0);
    updateVisibility();
    emit enabledChanged(enabled);
}

void ExtraStartPage::debugStateChanged(DBGSTATE state)
{
    if(state == initialized || state == paused || state == running)
        mDebugging = true;
    else if(state == stopped)
    {
        mDebugging = false;
        mDismissed = false;
        refresh();
    }
    updateVisibility();
}

void ExtraStartPage::updateVisibility()
{
    const bool show = mEnabled && !mDebugging && !mDismissed;
    if(show)
    {
        setGeometry(mHost->rect());
        raise();
    }
    setVisible(show);
}

bool ExtraStartPage::eventFilter(QObject* watched, QEvent* event)
{
    if(watched == mHost && (event->type() == QEvent::Resize || event->type() == QEvent::Show))
    {
        setGeometry(mHost->rect());
        if(isVisible())
            raise();
    }
    return QWidget::eventFilter(watched, event);
}

void ExtraStartPage::applyTheme()
{
    const GuidePalette p = guidePalette();
    const QColor primaryText = contrastRatio(p.bg, p.accent) >= 3.0 ? p.bg : (p.dark ? QColor(Qt::black) : QColor(Qt::white));
    setStyleSheet(QStringLiteral(
                      "QWidget#StartContent, QScrollArea#StartScroll { background: transparent; }"
                      "QScrollArea#StartScroll > QWidget > QWidget { background: transparent; }"
                      "QFrame#Card, QFrame#Drop { background-color: %1; border: 1px solid %2; border-radius: 12px; }"
                      "QFrame#Drop[dragging=\"true\"] { border: 2px dashed %3; background-color: %4; }"
                      "QLabel { color: %5; background: transparent; border: none; }"
                      "QLabel#CardTitle { color: %3; font-size: 12pt; font-weight: 600; }"
                      "QLabel#Subtitle, QLabel#Muted { color: %6; }"
                      "QLabel#RecentName { color: %5; font-weight: 600; }"
                      "QLabel#RecentPath { color: %6; font-size: 8pt; }"
                      "QPushButton#Action { background-color: %7; color: %5; border: 1px solid %2; border-radius: 7px; padding: 6px 14px; }"
                      "QPushButton#Action:hover { border-color: %3; background-color: %4; }"
                      "QPushButton#Primary { background-color: %3; color: %8; border: none; border-radius: 7px; padding: 6px 14px; font-weight: 600; }"
                      "QPushButton#Primary:hover { background-color: %9; }"
                      "QPushButton#Small { background-color: transparent; color: %3; border: 1px solid %2; border-radius: 5px; padding: 2px 10px; }"
                      "QPushButton#Small:hover { background-color: %4; }"
                      "QPushButton#Close { background: transparent; color: %6; border: none; font-size: 12pt; }"
                      "QPushButton#Close:hover { color: %3; }"
                      "QFrame#RecentRow { background: transparent; border: none; border-radius: 6px; }"
                      "QFrame#RecentRow:hover { background-color: %7; }")
                  .arg(p.card.name(), p.border.name(), p.accent.name(), mixColor(p.card, p.accent, 0.12).name(), p.fg.name(),
                       p.muted.name(), p.card2.name(), primaryText.name(), mixColor(p.accent, p.fg, 0.2).name()));
    auto* logo = findChild<QLabel*>(QStringLiteral("Logo"));
    if(logo)
        logo->setText(QStringLiteral("<span style=\"font-size:30pt; font-weight:700; color:%1;\">x64dbg</span>"
                                     "<span style=\"font-size:30pt; font-weight:300; color:%2;\"> Extra</span>")
                      .arg(p.accent2.name(), p.accent.name()));
    update();
}

void ExtraStartPage::paintEvent(QPaintEvent*)
{
    const GuidePalette p = guidePalette();
    QPainter painter(this);
    painter.fillRect(rect(), p.bg);
    auto glow = [&](const QColor & color, const QPointF & center, double radius, int alpha)
    {
        QColor inner = color;
        inner.setAlpha(alpha);
        QColor outer = color;
        outer.setAlpha(0);
        QRadialGradient gradient(center, radius);
        gradient.setColorAt(0, inner);
        gradient.setColorAt(1, outer);
        painter.fillRect(rect(), gradient);
    };
    glow(p.accent, QPointF(width() * 0.85, 0), width() * 0.55, p.dark ? 38 : 28);
    glow(p.accent2, QPointF(width() * 0.1, height()), width() * 0.5, p.dark ? 26 : 18);
}

void ExtraStartPage::refresh()
{
    rebuildRecent();
}

void ExtraStartPage::rebuildRecent()
{
    while(QLayoutItem* item = mRecentLayout->takeAt(0))
    {
        if(item->widget())
            item->widget()->deleteLater();
        delete item;
    }
    const QStringList files = mRecentFiles ? mRecentFiles() : QStringList();
    int shown = 0;
    for(const QString & path : files)
    {
        if(path.isEmpty() || shown >= 8)
            continue;
        shown++;
        auto* row = new QFrame(mRecentBox);
        row->setObjectName(QStringLiteral("RecentRow"));
        auto* layout = new QHBoxLayout(row);
        layout->setContentsMargins(8, 4, 8, 4);
        auto* recon = new QPushButton(QStringLiteral("Recon"), row);
        recon->setObjectName(QStringLiteral("Small"));
        recon->setCursor(Qt::PointingHandCursor);
        auto* debug = new QPushButton(xtr(QStringLiteral("تشغيل")), row);
        debug->setObjectName(QStringLiteral("Small"));
        debug->setCursor(Qt::PointingHandCursor);
        layout->addWidget(recon);
        layout->addWidget(debug);
        layout->addStretch();
        auto* text = new QVBoxLayout();
        text->setSpacing(0);
        const QFileInfo info(path);
        auto* name = new QLabel(info.fileName(), row);
        name->setObjectName(QStringLiteral("RecentName"));
        name->setAlignment(readingEdge());
        auto* folder = new QLabel(QDir::toNativeSeparators(info.absolutePath()) + (info.exists() ? QString() : xtr(QStringLiteral("  (غير موجود)"))), row);
        folder->setObjectName(QStringLiteral("RecentPath"));
        folder->setAlignment(readingEdge());
        text->addWidget(name);
        text->addWidget(folder);
        layout->addLayout(text);
        debug->setEnabled(info.exists());
        recon->setEnabled(info.exists());
        connect(debug, &QPushButton::clicked, this, [this, path]()
        {
            emit openPathRequested(path);
        });
        connect(recon, &QPushButton::clicked, this, [this, path]()
        {
            emit reconPathRequested(path);
        });
        mRecentLayout->addWidget(row);
    }
    if(!shown)
    {
        auto* empty = new QLabel(xtr(QStringLiteral("لا توجد ملفات بعد. افتح ملفًا وسيظهر هنا.")), mRecentBox);
        empty->setObjectName(QStringLiteral("Muted"));
        empty->setAlignment(readingEdge());
        mRecentLayout->addWidget(empty);
    }
}

void ExtraStartPage::setDropped(const QString & path)
{
    mDroppedPath = path;
    const QFileInfo info(path);
    mDropText->setText(QStringLiteral("<b>%1</b><br><span style=\"font-size:8pt\">%2 · %3 KB</span>")
                       .arg(info.fileName().toHtmlEscaped(), QDir::toNativeSeparators(info.absolutePath()).toHtmlEscaped())
                       .arg((info.size() + 1023) / 1024));
    mDropText->setTextFormat(Qt::RichText);
    mDropDebug->setVisible(true);
    mDropRecon->setVisible(true);
}

void ExtraStartPage::dragEnterEvent(QDragEnterEvent* event)
{
    if(!event->mimeData()->hasUrls())
        return;
    event->acceptProposedAction();
    mDropZone->setProperty("dragging", true);
    mDropZone->style()->unpolish(mDropZone);
    mDropZone->style()->polish(mDropZone);
}

void ExtraStartPage::dragLeaveEvent(QDragLeaveEvent*)
{
    mDropZone->setProperty("dragging", false);
    mDropZone->style()->unpolish(mDropZone);
    mDropZone->style()->polish(mDropZone);
}

void ExtraStartPage::dropEvent(QDropEvent* event)
{
    dragLeaveEvent(nullptr);
    const auto urls = event->mimeData()->urls();
    if(urls.isEmpty() || !urls.first().isLocalFile())
        return;
    const QString path = urls.first().toLocalFile();
    if(QFileInfo(path).isFile())
    {
        event->acceptProposedAction();
        setDropped(path);
    }
}

