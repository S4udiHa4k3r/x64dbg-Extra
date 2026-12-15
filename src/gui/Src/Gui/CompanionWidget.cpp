// Companion character for x64dbg Extra (S4udiRoot).

#include "CompanionWidget.h"
#include "XLang.h"
#include "CompanionEffects.h"

#include "Bridge.h"
#include "Configuration.h"
#include "GuideTheme.h"

#include <QApplication>
#include <algorithm>
#include <QDateTime>
#include <QMap>
#include <QRegularExpression>
#include <QBitmap>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMainWindow>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScreen>
#include <QStatusBar>
#include <QTimer>
#include <QVBoxLayout>

#include <cmath>
#include <functional>

using namespace GuideTheme;

namespace
{
    const int kSpriteHeight = 118;   // logical pixels
    const int kHeadroom = 26;        // room above her head for "z z z"
    const int kFrameMs = 33;

    CompanionWidget* sInstance = nullptr;

    int randomBetween(int low, int high)
    {
        return QRandomGenerator::global()->bounded(low, high + 1);
    }
}

// ---------------------------------------------------------------------------
// Speech bubble
// ---------------------------------------------------------------------------
class CompanionBubble : public QFrame
{
public:
    explicit CompanionBubble(QWidget* parent)
        : QFrame(parent)
    {
        setAttribute(Qt::WA_TranslucentBackground);
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(16, 12, 16, 12 + kTail);
        layout->setSpacing(8);

        auto* titleRow = new QHBoxLayout();
        mClose = new QPushButton(QStringLiteral("✕"), this);
        mClose->setFixedSize(22, 22);
        mClose->setCursor(Qt::PointingHandCursor);
        mTitle = new QLabel(xtr(QStringLiteral("مرشدتك في x64dbg Extra ✦")), this);
        const bool arabic = XLang::isArabic();
        mTitle->setLayoutDirection(arabic ? Qt::RightToLeft : Qt::LeftToRight);
        // Close button on the leading edge for Arabic, trailing edge for English.
        titleRow->addWidget(arabic ? static_cast<QWidget*>(mClose) : static_cast<QWidget*>(mTitle));
        titleRow->addStretch();
        titleRow->addWidget(arabic ? static_cast<QWidget*>(mTitle) : static_cast<QWidget*>(mClose));
        layout->addLayout(titleRow);

        mText = new QLabel(this);
        mText->setWordWrap(true);
        mText->setTextFormat(Qt::RichText);
        mText->setLayoutDirection(arabic ? Qt::RightToLeft : Qt::LeftToRight);
        mText->setAlignment((arabic ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignTop);
        mText->setFixedWidth(330);
        layout->addWidget(mText);

        auto* grid = new QGridLayout();
        grid->setSpacing(6);
        next = makeButton(xtr(QStringLiteral("التالي ›")));
        guide = makeButton(xtr(QStringLiteral("افتح الدليل")));
        explain = makeButton(xtr(QStringLiteral("اشرح التعليمة")));
        basics = makeButton(xtr(QStringLiteral("تعلّم الأساسيات")));
        recon = makeButton(xtr(QStringLiteral("افحص ملف (Recon)")));
        hideButton = makeButton(xtr(QStringLiteral("إخفاء")));
        // right-to-left order
        grid->addWidget(next, 0, 2);
        grid->addWidget(guide, 0, 1);
        grid->addWidget(explain, 0, 0);
        grid->addWidget(basics, 1, 2);
        grid->addWidget(recon, 1, 1);
        grid->addWidget(hideButton, 1, 0);
        layout->addLayout(grid);

        autoHide = new QTimer(this);
        autoHide->setSingleShot(true);
        autoHide->setInterval(30000);
        connect(mClose, &QPushButton::clicked, this, [this]()
        {
            if(onClose)
                onClose();
        });
        connect(autoHide, &QTimer::timeout, this, [this]()
        {
            if(onClose)
                onClose();
        });
        applyTheme();
    }

    void setText(const QString & html)
    {
        mText->setText(html);
        // a word-wrapped label does not always report its full height to adjustSize()
        mText->setFixedHeight(mText->heightForWidth(mText->width()) + 4);
        // shrink as well as grow: a short line after a long one must not leave an empty box
        if(layout())
        {
            layout()->invalidate();
            layout()->activate();
        }
        resize(sizeHint());
        autoHide->start();
    }

    void applyTheme()
    {
        const GuidePalette p = guidePalette();
        mBackground = p.card;
        mBorder = p.accent;
        mTitle->setStyleSheet(QStringLiteral("QLabel { color: %1; font-weight: bold; }").arg(p.accent.name()));
        mText->setStyleSheet(QStringLiteral("QLabel { color: %1; font-size: 10pt; }").arg(p.fg.name()));
        const QString buttonStyle = QStringLiteral(
                                        "QPushButton { background-color: %1; color: %2; border: 1px solid %3; border-radius: 5px; padding: 4px 10px; }"
                                        "QPushButton:hover { background-color: %4; border-color: %5; }"
                                        "QPushButton:disabled { color: %6; }")
                                    .arg(p.card2.name(), p.fg.name(), p.border.name(), mixColor(p.card2, p.accent, 0.25).name(),
                                         p.accent.name(), p.muted.name());
        for(auto* button : { next, guide, explain, basics, recon, hideButton })
            button->setStyleSheet(buttonStyle);
        mClose->setStyleSheet(QStringLiteral("QPushButton { background: transparent; color: %1; border: none; font-weight: bold; }"
                                             "QPushButton:hover { color: %2; }").arg(p.muted.name(), p.accent.name()));
        update();
    }

    void setMoodColor(const QColor & color)
    {
        const GuidePalette p = guidePalette();
        mBorder = color.isValid() ? color : p.accent;
        mTitle->setStyleSheet(QStringLiteral("QLabel { color: %1; font-weight: bold; }").arg(mBorder.name()));
        update();
    }

    int tailX = 40;
    QPushButton* next;
    QPushButton* guide;
    QPushButton* explain;
    QPushButton* basics;
    QPushButton* recon;
    QPushButton* hideButton;
    QTimer* autoHide;
    std::function<void()> onClose;

    static const int kTail = 12;

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF box = QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5 - kTail);
        QPainterPath path;
        path.addRoundedRect(box, 12, 12);
        const double tip = std::max(24.0, std::min(double(tailX), box.right() - 24.0));
        QPainterPath tail;
        tail.moveTo(tip - 10, box.bottom() - 1);
        tail.lineTo(tip, box.bottom() + kTail);
        tail.lineTo(tip + 10, box.bottom() - 1);
        tail.closeSubpath();
        path = path.united(tail);

        QColor shadow(0, 0, 0, 60);
        painter.setPen(Qt::NoPen);
        painter.setBrush(shadow);
        painter.drawPath(path.translated(0, 2));
        painter.setBrush(mBackground);
        painter.setPen(QPen(mBorder, 2.0));
        painter.drawPath(path);
    }

private:
    QPushButton* makeButton(const QString & text)
    {
        auto* button = new QPushButton(text, this);
        button->setCursor(Qt::PointingHandCursor);
        return button;
    }

    QLabel* mTitle;
    QLabel* mText;
    QPushButton* mClose;
    QColor mBackground;
    QColor mBorder;
};

// ---------------------------------------------------------------------------
// Companion
// ---------------------------------------------------------------------------
CompanionWidget::CompanionWidget(QMainWindow* window)
    : QWidget(window), mWindow(window)
{
    sInstance = this;
    const QPixmap source = loadMascot();
    if(!source.isNull())
    {
        qreal ratio = 1.0;
        if(QGuiApplication::primaryScreen())
            ratio = std::max<qreal>(1.0, QGuiApplication::primaryScreen()->devicePixelRatio());
        auto mirrored = [](const QPixmap & pixmap)
        {
            QPixmap result = QPixmap::fromImage(pixmap.toImage().mirrored(true, false));
            result.setDevicePixelRatio(pixmap.devicePixelRatio());
            return result;
        };
        mSprite = prepareSprite(source, ratio);
        mSpriteMirrored = mirrored(mSprite);
        // Optional animation frames: walk1.png, walk2.png, ... sit.png, talk.png (facing left)
        for(int i = 1; i <= 16; i++)
        {
            const QPixmap frame = loadMascotFile(QStringLiteral("walk%1.png").arg(i));
            if(frame.isNull())
                break;
            mWalk << prepareSprite(frame, ratio);
            mWalkMirrored << mirrored(mWalk.last());
        }
        const QPixmap sit = loadMascotFile(QStringLiteral("sit.png"));
        if(!sit.isNull())
        {
            mSit = prepareSprite(sit, ratio);
            mSitMirrored = mirrored(mSit);
        }
        const QPixmap talk = loadMascotFile(QStringLiteral("talk.png"));
        if(!talk.isNull())
        {
            mTalk = prepareSprite(talk, ratio);
            mTalkMirrored = mirrored(mTalk);
        }
        int widest = mSprite.width();
        for(const auto & frame : mWalk)
            widest = std::max(widest, frame.width());
        widest = std::max({ widest, mSit.width(), mTalk.width() });
        resize(int(widest / ratio) + 44, kSpriteHeight + kHeadroom);
    }
    setCursor(Qt::PointingHandCursor);
    setMouseTracking(true);

    mTimer = new QTimer(this);
    mTimer->setInterval(kFrameMs);
    connect(mTimer, &QTimer::timeout, this, &CompanionWidget::tick);
    mDecision = new QTimer(this);
    mDecision->setSingleShot(true);
    connect(mDecision, &QTimer::timeout, this, &CompanionWidget::decideNext);
    connect(Config(), SIGNAL(colorsUpdated()), this, SLOT(themeChanged()));
    mWindow->installEventFilter(this);
    mReactionTimer = new QTimer(this);
    mReactionTimer->setSingleShot(true);
    mReactionTimer->setInterval(450); // coalesce bursts (system breakpoint + entry breakpoint)
    connect(mReactionTimer, &QTimer::timeout, this, &CompanionWidget::react);
    connect(Bridge::getBridge(), SIGNAL(addMsgToLog(QByteArray)), this, SLOT(logMessage(QByteArray)));
    connect(Bridge::getBridge(), SIGNAL(dbgStateChanged(DBGSTATE)), this, SLOT(debugStateChanged(DBGSTATE)));

    mEffects = new CompanionEffects(mWindow);
    mEffects->setRaiseCallback([this]()
    {
        raise();
        if(mBubble && mBubble->isVisible())
            mBubble->raise();
    });
    mBodyTimer = new QTimer(this);
    mBodyTimer->setInterval(kFrameMs);
    connect(mBodyTimer, &QTimer::timeout, this, &CompanionWidget::bodyTick);
    mThinkTimer = new QTimer(this);
    mThinkTimer->setInterval(500);
    connect(mThinkTimer, &QTimer::timeout, this, [this]()
    {
        // the debugged program keeps running: she watches it with a "..." cloud
        const bool running = DbgIsDebugging() && Bridge::getBridge()->mIsRunning;
        mRunningTicks = running ? mRunningTicks + 1 : 0;
        const bool thinking = mEffects->emote() == CompanionEffects::Emote::Thinking;
        if(running && mRunningTicks >= 3 && !thinking &&
                isVisible() && mReactions && mState != State::Dragged && mState != State::Falling)
            mEffects->setEmote(CompanionEffects::Emote::Thinking, guidePalette().accent, headAnchor(), 0);
        else if(!running && thinking)
            mEffects->clearEmote();
    });
    mThinkTimer->start();
    QTimer::singleShot(5000, this, [this]()
    {
        mReady = true;
    });

    duint enabled = 1;
    if(BridgeSettingGetUint("Gui", "Companion", &enabled))
        mEnabled = enabled != 0;
    duint reactions = 1;
    if(BridgeSettingGetUint("Gui", "CompanionReactions", &reactions))
        mReactions = reactions != 0;
    mBoredAfterMs = randomBetween(25000, 45000);
    mX = 120;

    const bool show = isAvailable() && mEnabled;
    setVisible(show);
    if(show)
    {
        updateMask();
        reposition();
        setState(State::Resting);
        duint greeted = 0;
        if(!BridgeSettingGetUint("Gui", "CompanionGreeted", &greeted) || !greeted)
        {
            BridgeSettingSetUint("Gui", "CompanionGreeted", 1);
            QTimer::singleShot(2500, this, [this]()
            {
                if(isVisible())
                    showTip();
            });
        }
    }
}

bool CompanionWidget::isAvailable() const
{
    return !mSprite.isNull();
}

bool CompanionWidget::companionEnabled() const
{
    return mEnabled;
}

bool CompanionWidget::reactionsEnabled() const
{
    return mReactions;
}

void CompanionWidget::setReactionsEnabled(bool enabled)
{
    mReactions = enabled;
    BridgeSettingSetUint("Gui", "CompanionReactions", enabled ? 1 : 0);
}

QPixmap CompanionWidget::prepareSprite(const QPixmap & source, qreal ratio) const
{
    QPixmap sprite = source.scaledToHeight(int(kSpriteHeight * ratio), Qt::SmoothTransformation);
    sprite.setDevicePixelRatio(ratio);
    return sprite;
}

const QPixmap & CompanionWidget::currentSprite() const
{
    const bool right = mDirection > 0;
    if(mState == State::Walking && !mWalk.isEmpty())
        return right ? mWalkMirrored[mWalkFrame % mWalkMirrored.size()] : mWalk[mWalkFrame % mWalk.size()];
    if(!mSit.isNull() && (mState == State::Sitting || ((mState == State::SittingDown || mState == State::StandingUp) && mSitAmount > 0.5)))
        return right ? mSitMirrored : mSit;
    if(mState == State::Talking && !mTalk.isNull())
        return right ? mTalkMirrored : mTalk;
    return right ? mSpriteMirrored : mSprite;
}

int CompanionWidget::currentSink() const
{
    // With a dedicated sitting picture she does not need to sink behind the status bar
    if(!mSit.isNull())
        return 0;
    return int(mSitAmount * kSpriteHeight * 0.36);
}

void CompanionWidget::setCompanionEnabled(bool enabled)
{
    if(mEnabled == enabled && isVisible() == (enabled && isAvailable()))
        return;
    mEnabled = enabled;
    BridgeSettingSetUint("Gui", "Companion", enabled ? 1 : 0);
    if(!enabled || !isAvailable())
    {
        closeBubble();
        mTimer->stop();
        mDecision->stop();
        mBodyTimer->stop();
        mEffects->clearEmote();
        hide();
    }
    else
    {
        show();
        mSitAmount = 0.0;
        updateMask();
        reposition();
        setState(State::Resting);
    }
    emit enabledChanged(enabled);
}

int CompanionWidget::groundY() const
{
    int bottom = mWindow->height();
    if(mWindow->statusBar() && mWindow->statusBar()->isVisible())
        bottom = mWindow->statusBar()->geometry().top();
    return bottom - height();
}

void CompanionWidget::reposition()
{
    const double maxX = std::max(8.0, double(mWindow->width() - width() - 8));
    mX = std::max(8.0, std::min(mX, maxX));
    const int shake = mShake > 0 ? int(std::round(std::sin(mShake * 2.4) * std::min(5.0, 1.0 + mShake * 0.25))) : 0;
    if(mState == State::Dragged || mState == State::Falling)
    {
        move(int(mX) + shake, int(mY));
        raise();
        if(mEffects)
            mEffects->moveEmote(headAnchor());
        return;
    }
    int bob = mState == State::Walking && mWalk.isEmpty() ? -int(std::round(std::fabs(std::sin(mPhase)) * 3.0)) : 0;
    if(mHopFrame > 0)
        bob -= int(std::round(std::sin(3.14159265 * mHopFrame / 14.0) * 12.0));
    move(int(mX) + shake, groundY() + bob);
    raise();
    if(mEffects)
        mEffects->moveEmote(headAnchor());
    if(mBubble && mBubble->isVisible())
    {
        mBubble->adjustSize();
        const int centerX = int(mX) + width() / 2;
        int bx = centerX - mBubble->width() / 2;
        bx = std::max(8, std::min(bx, mWindow->width() - mBubble->width() - 8));
        const int by = std::max(8, y() + kHeadroom + 6 - mBubble->height());
        mBubble->move(bx, by);
        mBubble->tailX = centerX - bx;
        mBubble->raise();
        mBubble->update();
    }
}

void CompanionWidget::updateMask()
{
    if(!isAvailable())
        return;
    QPixmap frame(size());
    frame.fill(Qt::transparent);
    {
        QPainter painter(&frame);
        const QPixmap & sprite = currentSprite();
        const int spriteWidth = int(sprite.width() / sprite.devicePixelRatio());
        painter.drawPixmap((width() - spriteWidth) / 2, kHeadroom + currentSink(), sprite);
    }
    QRegion region(frame.mask());
    if(mState == State::Sitting)
        region += QRegion(width() - 30, 0, 30, kHeadroom); // the z z z
    setMask(region);
}

void CompanionWidget::paintEvent(QPaintEvent*)
{
    if(!isAvailable())
        return;
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    const GuidePalette p = guidePalette();
    const QPixmap & sprite = currentSprite();
    const int spriteWidth = int(sprite.width() / sprite.devicePixelRatio());
    const int sink = currentSink();
    double tilt = mState == State::Walking && mWalk.isEmpty() ? std::sin(mPhase) * 1.5 : 0.0;
    if(mWave > 0.0)
        tilt += std::sin(mWave * 11.0) * 7.0 * std::min(1.0, mWave);

    painter.save();
    if(mState == State::Dragged || mState == State::Falling)
    {
        // carried by the head: swing around the top of the sprite
        const QPointF pivot(width() / 2.0, kHeadroom + 6.0);
        painter.translate(pivot);
        painter.rotate(mSwing);
        painter.translate(-pivot);
    }
    const QPointF base(width() / 2.0, height());
    painter.translate(base);
    painter.rotate(tilt);
    painter.scale(1.0 + (1.0 - mSquash) * 0.6, mSquash);
    painter.translate(-base);
    painter.drawPixmap((width() - spriteWidth) / 2, kHeadroom + sink, sprite);
    painter.restore();

    if(mState == State::Sitting)
    {
        QFont font = painter.font();
        font.setBold(true);
        for(int i = 0; i < 3; i++)
        {
            const int phase = (mZzz + i * 2) % 6;
            QColor color = p.accent;
            color.setAlpha(60 + phase * 30);
            font.setPointSizeF(7.0 + i * 1.5);
            painter.setFont(font);
            painter.setPen(color);
            painter.drawText(QPointF(width() - 28 + i * 7, kHeadroom - 2 - i * 8 - (phase % 2)), QStringLiteral("z"));
        }
    }
}

void CompanionWidget::setState(State state)
{
    mState = state;
    switch(state)
    {
    case State::Walking:
        if(QRandomGenerator::global()->bounded(100) < 35)
            mDirection = -mDirection;
        mWalkLeft = randomBetween(120, 460);
        updateMask();
        mTimer->setInterval(kFrameMs);
        mTimer->start();
        break;
    case State::Resting:
        mTimer->stop();
        mPhase = 0.0;
        reposition();
        update();
        scheduleNext(1500, 4500);
        break;
    case State::SittingDown:
    case State::StandingUp:
        mDecision->stop();
        mTimer->setInterval(kFrameMs);
        mTimer->start();
        break;
    case State::Sitting:
        mWalkedMs = 0;
        mBoredAfterMs = randomBetween(25000, 50000);
        updateMask();
        mTimer->setInterval(400);
        mTimer->start();
        scheduleNext(15000, 30000);
        break;
    case State::Talking:
        mTimer->stop();
        mDecision->stop();
        mPhase = 0.0;
        reposition();
        update();
        break;
    case State::Dragged:
    case State::Falling:
        mDecision->stop();
        mSitAmount = 0.0;
        mHopFrame = 0;
        clearMask();
        mTimer->setInterval(kFrameMs);
        mTimer->start();
        break;
    }
}

void CompanionWidget::scheduleNext(int minMs, int maxMs)
{
    mDecision->start(randomBetween(minMs, maxMs));
}

void CompanionWidget::decideNext()
{
    if(!isVisible())
        return;
    if(mHovered)
    {
        scheduleNext(1500, 2500);
        return;
    }
    if(mState == State::Resting)
        setState(State::Walking);
    else if(mState == State::Sitting)
        setState(State::StandingUp);
}

void CompanionWidget::tick()
{
    if(!isVisible() || mWindow->isMinimized())
    {
        mTimer->stop();
        return;
    }
    switch(mState)
    {
    case State::Walking:
    {
        if(mHovered)
            return;
        const double step = 1.6;
        mPhase += 0.24;
        mX += mDirection * step;
        mWalkLeft -= step;
        mWalkedMs += kFrameMs;
        if(!mWalk.isEmpty())
        {
            const int frame = int(mWalkedMs / 130);
            if(frame != mWalkFrame)
            {
                mWalkFrame = frame;
                updateMask();
            }
        }
        const double maxX = std::max(8.0, double(mWindow->width() - width() - 8));
        if(mX <= 8.0 || mX >= maxX)
        {
            mDirection = mX <= 8.0 ? 1 : -1;
            updateMask();
        }
        reposition();
        update();
        if(mWalkLeft <= 0)
            setState(mWalkedMs > mBoredAfterMs ? State::SittingDown : State::Resting);
        break;
    }
    case State::SittingDown:
        mSitAmount = std::min(1.0, mSitAmount + 0.05);
        updateMask();
        update();
        if(mSitAmount >= 1.0)
            setState(State::Sitting);
        break;
    case State::Sitting:
        mZzz++;
        update();
        break;
    case State::StandingUp:
        mSitAmount = std::max(0.0, mSitAmount - 0.08);
        updateMask();
        update();
        if(mSitAmount <= 0.0)
        {
            if(mTalkAfterStanding)
            {
                mTalkAfterStanding = false;
                setState(State::Talking);
                showTip();
            }
            else
                setState(State::Walking);
        }
        break;
    case State::Talking:
        if(mHopFrame > 0)
        {
            mHopFrame--;
            reposition();
        }
        if(mHopFrame <= 0)
            mTimer->stop();
        break;
    case State::Dragged:
        // the swing settles when the mouse stops moving
        if(QDateTime::currentMSecsSinceEpoch() - mLastDragMs > 60)
        {
            mSwing *= 0.86;
            mDragVelocity *= 0.5;
        }
        update();
        break;
    case State::Falling:
    {
        mVelY += 1.25;
        mX += mVelX;
        mY += mVelY;
        mVelX *= 0.985;
        mSwing = mSwing * 0.9 + mVelX * -0.8 * 0.1;
        const double maxX = std::max(8.0, double(mWindow->width() - width() - 8));
        if(mX <= 8.0 || mX >= maxX)
        {
            mX = mX <= 8.0 ? 8.0 : maxX;
            mVelX = -mVelX * 0.5;
            mDirection = mVelX > 0 ? 1 : -1;
            mEffects->burst(CompanionEffects::Particle::Star, QPointF(mX <= 8.0 ? 10.0 : mWindow->width() - 10.0, bodyCenter().y()), 5, guidePalette().accent2);
        }
        const double ground = groundY();
        if(mY < 0)
        {
            mY = 0;
            mVelY = std::fabs(mVelY) * 0.3;
        }
        if(mY >= ground)
        {
            mY = ground;
            if(mVelY > 8.0 && mBounces < 2)
            {
                // bounce
                mBounces++;
                mVelY = -mVelY * 0.36;
                mSquash = 0.72;
                mSquashVelocity = 0.0;
                startBodyFx();
                mEffects->burst(CompanionEffects::Particle::Dust, feet(), 7, QColor());
            }
            else
            {
                reposition();
                land();
                break;
            }
        }
        reposition();
        update();
        break;
    }
    default:
        mTimer->stop();
        break;
    }
}

void CompanionWidget::hop()
{
    // Turn toward the middle of the window and do a small jump
    const int newDirection = mX + width() / 2 < mWindow->width() / 2 ? 1 : -1;
    if(newDirection != mDirection)
    {
        mDirection = newDirection;
        updateMask();
    }
    mHopFrame = 14;
    mTimer->setInterval(kFrameMs);
    mTimer->start();
}

void CompanionWidget::mousePressEvent(QMouseEvent* event)
{
    if(event->button() == Qt::RightButton)
    {
        QMenu menu(this);
        menu.addAction(xtr(QStringLiteral("نصيحة")), this, &CompanionWidget::showTip);
        menu.addAction(xtr(QStringLiteral("افتح دليل المبتدئين")), this, &CompanionWidget::openGuideRequested);
        auto* reactionsAction = menu.addAction(xtr(QStringLiteral("تعلّق على نقاط التوقف والأخطاء")));
        reactionsAction->setCheckable(true);
        reactionsAction->setChecked(mReactions);
        connect(reactionsAction, &QAction::toggled, this, &CompanionWidget::setReactionsEnabled);
        menu.addSeparator();
        menu.addAction(xtr(QStringLiteral("إخفاء الشخصية (View ← Show companion لإرجاعها)")), this, [this]()
        {
            setCompanionEnabled(false);
        });
        menu.exec(event->globalPos());
        return;
    }
    if(event->button() != Qt::LeftButton)
        return;
    mPressed = true;
    mDragMoved = false;
    mPressGlobal = event->globalPos();
    mGrabOffset = event->pos();
    mLastDragPos = mWindow->mapFromGlobal(event->globalPos());
    mLastDragMs = QDateTime::currentMSecsSinceEpoch();
    mDragVelocity = QPointF();
    if(mState == State::Falling)
    {
        // caught in mid-air
        mDragMoved = true;
        mY = y();
        setState(State::Dragged);
        setCursor(Qt::ClosedHandCursor);
    }
}

void CompanionWidget::startDrag()
{
    closeBubble();
    mY = y();
    setState(State::Dragged);
    setCursor(Qt::ClosedHandCursor);
    const GuidePalette p = guidePalette();
    mEffects->setEmote(CompanionEffects::Emote::Panic, p.warn, headAnchor(), 1400);
    mEffects->burst(CompanionEffects::Particle::Sweat, headAnchor(), 4, QColor());
}

void CompanionWidget::mouseMoveEvent(QMouseEvent* event)
{
    if(!mPressed)
        return;
    if(!mDragMoved)
    {
        if((event->globalPos() - mPressGlobal).manhattanLength() < 7)
            return;
        mDragMoved = true;
        startDrag();
    }
    const QPoint position = mWindow->mapFromGlobal(event->globalPos());
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const double elapsed = std::max<qint64>(1, now - mLastDragMs);
    const QPointF velocity = QPointF(position - mLastDragPos) * (kFrameMs / elapsed);
    mDragVelocity = mDragVelocity * 0.5 + velocity * 0.5;
    mLastDragPos = position;
    mLastDragMs = now;

    const QPoint topLeft = position - mGrabOffset;
    mX = topLeft.x();
    mY = std::max(0, std::min(topLeft.y(), groundY()));
    const double target = std::max(-38.0, std::min(38.0, -mDragVelocity.x() * 2.2));
    mSwing = mSwing * 0.6 + target * 0.4;
    if(std::fabs(mDragVelocity.x()) > 1.5)
    {
        const int direction = mDragVelocity.x() > 0 ? 1 : -1;
        if(direction != mDirection)
        {
            mDirection = direction;
            update();
        }
    }
    reposition();
    update();
}

void CompanionWidget::mouseReleaseEvent(QMouseEvent* event)
{
    if(event->button() != Qt::LeftButton || !mPressed)
        return;
    mPressed = false;
    setCursor(Qt::PointingHandCursor);
    if(mDragMoved)
    {
        // let go: she falls (and can be thrown)
        mVelX = std::max(-28.0, std::min(28.0, mDragVelocity.x()));
        mVelY = std::max(-24.0, std::min(12.0, mDragVelocity.y()));
        mFallStartY = std::min<double>(mY, mY + std::min(0.0, mVelY) * 6);
        mBounces = 0;
        setState(State::Falling);
        if(std::fabs(mVelX) > 12.0 || mVelY < -12.0)
            mEffects->setEmote(CompanionEffects::Emote::Panic, guidePalette().danger, headAnchor(), 1200);
        return;
    }
    if(mState == State::Sitting || mState == State::SittingDown)
    {
        mTalkAfterStanding = true;
        setState(State::StandingUp);
        return;
    }
    showTip();
}

void CompanionWidget::mouseDoubleClickEvent(QMouseEvent* event)
{
    if(event->button() != Qt::LeftButton)
        return;
    static const char16_t* const lines[] =
    {
        u"يا هلا! ♥ مبسوطة إنك تتعلم معي.",
        u"هههه دغدغتني! ♥ كمّل شغلك الحلو.",
        u"♥ أنت شاطر! ولا تنسى: البرامج المشبوهة داخل VM دايمًا.",
        u"تبيني أرقص؟ ♪ طيب، بس بعدها نرجع للـ disassembly!"
    };
    static int next = 0;
    const int index = next++ % 4;
    showBubble(xtr(QString::fromUtf16(lines[index])), true, index == 3 ? Mood::Goodbye : Mood::Happy);
    playMood(index == 3 ? Mood::Goodbye : Mood::Happy);
    mSquash = 0.78;
    mSquashVelocity = 0.0;
    startBodyFx();
}

void CompanionWidget::land()
{
    const double fell = groundY() - mFallStartY;
    mVelX = 0.0;
    mVelY = 0.0;
    mSwing = 0.0;
    mSquash = fell > 60 ? 0.7 : 0.85;
    mSquashVelocity = 0.0;
    setState(State::Resting);
    startBodyFx();
    const GuidePalette p = guidePalette();
    mEffects->burst(CompanionEffects::Particle::Dust, feet(), fell > 60 ? 12 : 5, QColor());
    if(fell > 150)
    {
        mEffects->ring(feet(), p.muted);
        mEffects->setEmote(CompanionEffects::Emote::Dizzy, p.accent, headAnchor(), 2600);
        static const char16_t* const ouch[] =
        {
            u"آخ! دخت… شوي شوي عليّ 😵",
            u"طحت! بس عادي، المصحح أقوى من كذا.",
            u"ووه! حسبتني breakpoint وتبي توقفني؟"
        };
        static int next = 0;
        QString line = xtr(QString::fromUtf16(ouch[next++ % 3]));
        line.remove(QString::fromUtf16(u" 😵"));
        showBubble(line, true, Mood::Question);
    }
    else
        mEffects->setEmote(CompanionEffects::Emote::Star, p.good, headAnchor(), 1100);
}

// ---------------------------------------------------------------------------
// Body animation: squash and stretch, shaking, waving
// ---------------------------------------------------------------------------
void CompanionWidget::startBodyFx()
{
    clearMask();
    if(!mBodyTimer->isActive())
        mBodyTimer->start();
}

void CompanionWidget::bodyTick()
{
    bool active = false;
    if(mSquash != 1.0 || mSquashVelocity != 0.0)
    {
        mSquashVelocity = (mSquashVelocity + (1.0 - mSquash) * 0.32) * 0.72;
        mSquash += mSquashVelocity;
        if(std::fabs(1.0 - mSquash) < 0.004 && std::fabs(mSquashVelocity) < 0.004)
        {
            mSquash = 1.0;
            mSquashVelocity = 0.0;
        }
        else
            active = true;
    }
    if(mShake > 0)
    {
        mShake--;
        active = true;
    }
    if(mWave > 0.0)
    {
        mWave = std::max(0.0, mWave - kFrameMs / 1000.0);
        active = true;
    }
    if(mState != State::Dragged && mState != State::Falling)
        reposition();
    update();
    if(!active)
    {
        mBodyTimer->stop();
        if(mState != State::Dragged && mState != State::Falling)
            updateMask();
    }
}

QPointF CompanionWidget::bodyCenter() const
{
    return QPointF(x() + width() / 2.0, y() + kHeadroom + kSpriteHeight * 0.45);
}

QPointF CompanionWidget::feet() const
{
    return QPointF(x() + width() / 2.0, y() + height() - 3.0);
}

QPointF CompanionWidget::headAnchor() const
{
    // next to her face, on the side she is looking at, kept inside the window
    const QPixmap & sprite = currentSprite();
    const double spriteWidth = sprite.isNull() ? 60.0 : sprite.width() / sprite.devicePixelRatio();
    double ax = x() + width() / 2.0 + mDirection * (spriteWidth * 0.42 + 16.0);
    const double ay = y() + kHeadroom + 16.0 + currentSink();
    if(ax < 26 || ax > mWindow->width() - 26)
        ax = x() + width() / 2.0 - mDirection * (spriteWidth * 0.42 + 16.0);
    return QPointF(ax, ay);
}

QColor CompanionWidget::moodColor(Mood mood) const
{
    const GuidePalette p = guidePalette();
    switch(mood)
    {
    case Mood::Warning:
    case Mood::Question:
        return p.warn;
    case Mood::Panic:
        return p.danger;
    case Mood::Happy:
    case Mood::Proud:
        return p.good;
    case Mood::Goodbye:
        return p.accent2;
    default:
        return p.accent;
    }
}

void CompanionWidget::playMood(Mood mood)
{
    if(!isVisible())
        return;
    using Emote = CompanionEffects::Emote;
    using Particle = CompanionEffects::Particle;
    const GuidePalette p = guidePalette();
    const QPointF center = bodyCenter();
    const QPointF head = headAnchor();
    switch(mood)
    {
    case Mood::Info:
        mEffects->setEmote(Emote::Alert, p.accent, head, 2200);
        mEffects->ring(feet(), p.accent);
        break;
    case Mood::Alert:
        mEffects->setEmote(Emote::Alert, p.accent, head, 2600);
        mEffects->ring(feet(), p.accent);
        mEffects->burst(Particle::Spark, center, 10, p.accent);
        break;
    case Mood::Warning:
        mEffects->setEmote(Emote::Alert, p.warn, head, 3200);
        mEffects->flash(p.warn, 900);
        mEffects->ring(feet(), p.warn);
        mEffects->burst(Particle::Spark, center, 10, p.warn);
        mShake = 6;
        break;
    case Mood::Question:
        mEffects->setEmote(Emote::Question, p.warn, head, 2800);
        mEffects->burst(Particle::Sweat, head, 5, QColor());
        mShake = 8;
        break;
    case Mood::Panic:
        mEffects->setEmote(Emote::Panic, p.danger, head, 3800);
        mEffects->flash(p.danger, 1400);
        mEffects->ring(feet(), p.danger);
        mEffects->burst(Particle::Sweat, head, 9, QColor());
        mEffects->burst(Particle::Spark, center, 16, p.danger);
        mShake = 24;
        break;
    case Mood::Happy:
        mEffects->setEmote(Emote::Heart, QColor(255, 92, 140), head, 2200);
        mEffects->burst(Particle::Heart, center, 8, QColor(255, 92, 140));
        break;
    case Mood::Proud:
        mEffects->setEmote(Emote::Star, QColor(255, 200, 60), head, 2400);
        mEffects->burst(Particle::Confetti, QPointF(center.x(), center.y() - 40), 34, QColor());
        mEffects->burst(Particle::Star, center, 8, QColor(255, 200, 60));
        break;
    case Mood::Goodbye:
        mEffects->setEmote(Emote::Note, p.accent2, head, 2600);
        mEffects->burst(Particle::Note, head, 5, p.accent2);
        mWave = 1.8;
        break;
    }
    startBodyFx();
}

void CompanionWidget::enterEvent(QEvent* event)
{
    mHovered = true;
    if((mState == State::Walking || mState == State::Resting) && mEffects->emote() == CompanionEffects::Emote::None &&
            QRandomGenerator::global()->bounded(100) < 30)
        mEffects->setEmote(CompanionEffects::Emote::Heart, QColor(255, 92, 140), headAnchor(), 1200);
    QWidget::enterEvent(event);
}

void CompanionWidget::leaveEvent(QEvent* event)
{
    mHovered = false;
    QWidget::leaveEvent(event);
}

bool CompanionWidget::eventFilter(QObject* watched, QEvent* event)
{
    if(watched == mWindow && isVisible())
    {
        switch(event->type())
        {
        case QEvent::Resize:
        case QEvent::LayoutRequest:
            if(mEffects->isVisible())
                mEffects->setGeometry(mWindow->rect());
            if(mState == State::Dragged || mState == State::Falling)
                mY = std::min<double>(mY, groundY());
            reposition();
            break;
        case QEvent::WindowStateChange:
        case QEvent::Show:
            if(!mWindow->isMinimized() && mState != State::Talking && !mTimer->isActive() && !mDecision->isActive())
                setState(State::Resting);
            break;
        default:
            break;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void CompanionWidget::themeChanged()
{
    if(mBubble)
        mBubble->applyTheme();
    update();
    if(mReady && isVisible() && !mWindow->isMinimized())
    {
        // a new look: she sparkles
        const GuidePalette p = guidePalette();
        mEffects->burst(CompanionEffects::Particle::Spark, bodyCenter(), 12, p.accent);
        mEffects->burst(CompanionEffects::Particle::Star, bodyCenter(), 5, p.accent2);
        mEffects->setEmote(CompanionEffects::Emote::Star, p.accent, headAnchor(), 1300);
        mSquash = 0.85;
        mSquashVelocity = 0.0;
        startBodyFx();
    }
}

void CompanionWidget::closeBubble()
{
    if(mBubble)
    {
        mBubble->autoHide->stop();
        mBubble->hide();
    }
    if(mState == State::Talking)
        setState(State::Resting);
}

void CompanionWidget::showTip()
{
    if(!isAvailable() || !mEnabled)
        return;
    if(!mBubble)
    {
        mBubble = new CompanionBubble(mWindow);
        mBubble->onClose = [this]()
        {
            closeBubble();
        };
        connect(mBubble->next, &QPushButton::clicked, this, &CompanionWidget::showTip);
        connect(mBubble->guide, &QPushButton::clicked, this, [this]()
        {
            emit openGuideRequested();
            closeBubble();
        });
        connect(mBubble->explain, &QPushButton::clicked, this, [this]()
        {
            emit explainRequested();
            closeBubble();
        });
        connect(mBubble->basics, &QPushButton::clicked, this, [this]()
        {
            emit basicsRequested();
            closeBubble();
        });
        connect(mBubble->recon, &QPushButton::clicked, this, [this]()
        {
            emit reconRequested();
            closeBubble();
        });
        connect(mBubble->hideButton, &QPushButton::clicked, this, [this]()
        {
            setCompanionEnabled(false);
        });
    }
    showBubble(nextTipText(), false);
}

void CompanionWidget::showBubble(const QString & html, bool reaction, Mood mood)
{
    if(!mBubble)
    {
        showTip(); // creates the bubble, then fall through with the real text
        if(!mBubble)
            return;
    }
    if(mState == State::Sitting || mState == State::SittingDown || mState == State::StandingUp)
    {
        mSitAmount = 0.0;
        updateMask();
    }
    if(mState != State::Talking)
        setState(State::Talking);
    if(mState == State::Dragged || mState == State::Falling)
        return;
    mBubble->explain->setEnabled(DbgIsDebugging() && !DbgIsRunning());
    mBubble->setMoodColor(reaction ? moodColor(mood) : QColor());
    mBubble->setText(html);
    mBubble->autoHide->start(reaction ? 14000 : 30000);
    mBubble->show();
    if(reaction)
        hop();
    reposition();
}

QString CompanionWidget::nextTipText()
{
    static const char* const idleTips[] =
    {
        "أهلًا! أنا مرشدتك في <b>x64dbg Extra</b>. اضغط عليّ متى ما احتجت مساعدة، وأنا أتمشى هنا وما أزعجك.",
        "ابدأ بفتح ملف من <b>File ← Open</b> أو اضغط <b>F3</b>. البرنامج يتوقف قبل أن يبدأ، فتقدر تتفرج عليه بأمان.",
        "تبي تعرف وش الملف قبل تشغيله؟ زر <b>افحص ملف (Recon)</b> يعطيك نوعه واللغة والمضغِّط بدون ما يشغّله.",
        "أي برنامج مشبوه شغّله داخل <b>VM</b> أو <b>Windows Sandbox</b>، مو على جهازك الأساسي. في Recon زر يفتحه لك في Sandbox بدون إنترنت.",
        "تقدر تغيّر شكل البرنامج من <b>Options ← Theme</b>، وأنا والدليل نتلوّن معك.",
        "ما تعرف من وين تبدأ؟ <b>تعلّم الأساسيات</b> يشرح المسجلات والمكدس والأعلام من الصفر.",
    };
    static const char* const pausedTips[] =
    {
        "أنت متوقف الحين. <b>F7</b> يدخل داخل الـ call (Step Into)، و <b>F8</b> ينفّذه ويتخطاه (Step Over).",
        "<b>F2</b> يحط نقطة توقف على السطر المحدد، و <b>F9</b> يكمل التشغيل لين يوصل لها.",
        "<b>Ctrl+G</b> ينقلك لأي عنوان أو دالة. جرّب تكتب <span dir=\"ltr\">VirtualAlloc</span>.",
        "القيم الحمراء في نافذة <b>Registers</b> هي اللي تغيّرت في آخر خطوة. راقبها وأنت تمشي خطوة خطوة.",
        "تبي شرح التعليمة اللي أنت عليها بالعربي؟ اضغط <b>اشرح التعليمة</b>.",
        "<b>Ctrl+F9</b> يكمل لين نهاية الدالة الحالية (Execute till return). مفيد إذا دخلت دالة بالغلط.",
        "<b>Alt+K</b> يعرض Call Stack: مين استدعى الدالة اللي أنت فيها.",
        "Malware Analyzer ← <b>Behavior</b> يطلع لك قدرات البرنامج (حقن، تشفير، اتصال...) مربوطة بـ MITRE ATT&amp;CK.",
        "بعد ما ترجع دالة، نتيجتها غالبًا في <b>EAX/RAX</b>.",
    };
    static const char* const runningTips[] =
    {
        "البرنامج شغّال الحين. <b>F12</b> يوقفه مؤقتًا عشان تشوف وين وصل.",
        "إذا علّق البرنامج، افتح تبويب <b>Threads</b> وشوف كل خيط وين واقف.",
    };

    QStringList tips;
    if(!DbgIsDebugging())
        for(const char* tip : idleTips)
            tips << xtr(QString::fromUtf8(tip));
    else if(DbgIsRunning())
        for(const char* tip : runningTips)
            tips << xtr(QString::fromUtf8(tip));
    else
        for(const char* tip : pausedTips)
            tips << xtr(QString::fromUtf8(tip));
    const QString tip = tips.at(mTipIndex % tips.size());
    mTipIndex++;
    return tip;
}

// ---------------------------------------------------------------------------
// Reactions to debugger events
// ---------------------------------------------------------------------------
void CompanionWidget::say(const QString & html, Mood mood)
{
    if(sInstance)
        sInstance->queueReaction(html, 2, mood);
}

void CompanionWidget::queueReaction(const QString & html, int priority, Mood mood)
{
    if(!mReactions || !mEnabled || !isAvailable() || mWindow->isMinimized())
        return;
    // keep the most important message of a burst (an exception beats a breakpoint)
    if(mReactionTimer->isActive() && priority < mPendingPriority)
        return;
    mPendingReaction = html;
    mPendingPriority = priority;
    mPendingMood = mood;
    mReactionTimer->start();
}

void CompanionWidget::react()
{
    if(mPendingReaction.isEmpty())
        return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    // do not chatter while the user is stepping through many breakpoints quickly
    if(now - mLastReactionMs < 2500 && mPendingPriority < 2)
    {
        mPendingReaction.clear();
        return;
    }
    if(mState == State::Dragged || mState == State::Falling)
    {
        mPendingReaction.clear();
        return;
    }
    mLastReactionMs = now;
    if(mEffects->emote() == CompanionEffects::Emote::Thinking)
        mEffects->clearEmote();
    showBubble(mPendingReaction, true, mPendingMood);
    playMood(mPendingMood);
    mPendingReaction.clear();
    mPendingPriority = 0;
}

void CompanionWidget::debugStateChanged(DBGSTATE state)
{
    const bool thinking = mEffects->emote() == CompanionEffects::Emote::Thinking;
    switch(state)
    {
    case running:
        break;
    case paused:
        if(thinking)
            mEffects->clearEmote();
        mPauseCount++;
        if(mPauseCount == 25 || mPauseCount == 80 || (mPauseCount > 80 && mPauseCount % 200 == 0))
        {
            static const char16_t* const cheers[] =
            {
                u"<b>%1 وقفة</b> وأنت تتتبّع الكود — هذا هو الشغل الصح! حط تعليق (<b>;</b>) على أي سطر فهمته عشان ترجع له.",
                u"<b>%1 وقفة!</b> نفَسك طويل ماشاء الله. جرّب <b>Ctrl+F9</b> (Run until return) لما تبي تطلع من دالة بسرعة.",
                u"<b>%1 وقفة</b>… محلل محترف! لا تنسى تحفظ الشغل: الـ labels والتعليقات تنحفظ في قاعدة البيانات تلقائيًا."
            };
            const int index = mPauseCount == 25 ? 0 : mPauseCount == 80 ? 1 : 2;
            queueReaction(xtr(QString::fromUtf16(cheers[index])).arg(mPauseCount), 1, Mood::Proud);
        }
        break;
    case stopped:
        if(thinking)
            mEffects->clearEmote();
        mPauseCount = 0;
        break;
    default:
        break;
    }
}

QString CompanionWidget::breakpointText(const QString & kind, const QString & where) const
{
    QString instruction;
    const duint cip = DbgValFromString("cip");
    BASIC_INSTRUCTION_INFO info;
    memset(&info, 0, sizeof(info));
    if(cip && DbgIsDebugging())
    {
        DbgDisasmFastAt(cip, &info);
        instruction = QString::fromUtf8(info.instruction).trimmed();
    }
    QString lead;
    const QString lower = kind.toLower();
    if(lower.contains(QStringLiteral("tls")))
        lead = xtr(QStringLiteral("وقفنا عند <b>TLS Callback</b>: كود يشتغل <b>قبل</b> نقطة الدخول، ومكان مفضّل لحيل كشف المصحح. راقبه زين!"));
    else if(lower.contains(QStringLiteral("entry")))
        lead = xtr(QStringLiteral("وصلنا <b>نقطة الدخول</b> (Entry Point): من هنا يبدأ كود البرنامج نفسه."));
    else if(lower.contains(QStringLiteral("hardware")))
        lead = xtr(QStringLiteral("اشتغلت <b>Hardware breakpoint</b>: المعالج نفسه أوقف البرنامج لما وصل هذا المكان أو لمس هذه الذاكرة."));
    else if(lower.contains(QStringLiteral("memory")))
        lead = xtr(QStringLiteral("اشتغلت <b>Memory breakpoint</b>: البرنامج لمس الذاكرة اللي تراقبها."));
    else if(lower.contains(QStringLiteral("dll")))
        lead = xtr(QStringLiteral("انحمّلت مكتبة DLL كنت تراقبها."));
    else
        lead = xtr(QStringLiteral("وقفنا عند <b>نقطة توقف</b>."));
    QString html = lead;
    if(!where.isEmpty())
        html += xtr(QStringLiteral("<br>المكان: <span dir=\"ltr\"><b>%1</b></span>")).arg(where.toHtmlEscaped());
    if(!instruction.isEmpty())
        html += xtr(QStringLiteral("<br>التعليمة: <span dir=\"ltr\" style=\"font-family:Consolas\">%1</span>")).arg(instruction.toHtmlEscaped());
    html += xtr(QStringLiteral("<br><span style=\"font-size:9pt\">F7 تدخل، F8 تتخطى، F9 تكمل — أو اضغط «اشرح التعليمة».</span>"));
    return html;
}

QString CompanionWidget::exceptionText(bool lastChance, const QString & address, const QString & code, const QString & name) const
{
    static const QMap<QString, QString> explanations =
    {
        { QStringLiteral("C0000005"), xtr(QStringLiteral("البرنامج حاول يقرأ أو يكتب في عنوان ذاكرة غير مسموح (مؤشر فاسد أو NULL). في البرمجيات الخبيثة أحيانًا يكون متعمَّدًا ليختبر وجود المصحح عبر SEH.")) },
        { QStringLiteral("80000003"), xtr(QStringLiteral("تعليمة <b>int3</b> موجودة داخل البرنامج نفسه. إذا ما حطيتها أنت، فممكن البرنامج يستخدمها ليكشف المصحح.")) },
        { QStringLiteral("80000004"), xtr(QStringLiteral("استثناء خطوة واحدة (Trap Flag أو hardware breakpoint). بعض البرامج تسببه عمدًا لتكشف المصحح.")) },
        { QStringLiteral("C0000094"), xtr(QStringLiteral("قسمة على صفر.")) },
        { QStringLiteral("C000001D"), xtr(QStringLiteral("تعليمة غير صالحة: غالبًا قفز إلى بيانات بدل كود، أو تعليمة ud2 متعمَّدة.")) },
        { QStringLiteral("C0000096"), xtr(QStringLiteral("تعليمة تحتاج صلاحيات النواة (مثل hlt أو in/out) — بعض البرامج تستخدمها لاختبار الأجهزة الوهمية.")) },
        { QStringLiteral("C00000FD"), xtr(QStringLiteral("امتلأ المكدس: غالبًا استدعاء ذاتي (recursion) بلا نهاية.")) },
        { QStringLiteral("C0000409"), xtr(QStringLiteral("حماية المكدس /GS اكتشفت تخريبًا (buffer overflow) أو البرنامج طلب إنهاءً فوريًا (fail-fast).")) },
        { QStringLiteral("C0000374"), xtr(QStringLiteral("تلف في الـ heap: كتابة خارج حدود ذاكرة محجوزة أو تحرير نفس الذاكرة مرتين.")) },
        { QStringLiteral("C0000008"), xtr(QStringLiteral("استخدام handle غير صالح. استدعاء CloseHandle بقيمة وهمية حيلة معروفة لكشف المصحح.")) },
        { QStringLiteral("80000001"), xtr(QStringLiteral("لمس صفحة محمية (guard page). x64dbg يستخدمها لنقاط توقف الذاكرة، وبعض البرامج تستخدمها لكشفه.")) },
        { QStringLiteral("E06D7363"), xtr(QStringLiteral("استثناء C++ عادي (throw). غالبًا البرنامج يلتقطه بنفسه، اضغط F9 وكمّل.")) },
        { QStringLiteral("E0434352"), xtr(QStringLiteral("استثناء .NET (CLR). للبرامج المكتوبة بـ .NET استخدم dnSpyEx بدل x64dbg.")) },
        { QStringLiteral("40010006"), xtr(QStringLiteral("OutputDebugString: البرنامج يرسل رسالة للمصحح (وأحيانًا يستخدمها ليكشفه).")) },
        { QStringLiteral("4001000A"), xtr(QStringLiteral("OutputDebugString: البرنامج يرسل رسالة للمصحح (وأحيانًا يستخدمها ليكشفه).")) },
        { QStringLiteral("406D1388"), xtr(QStringLiteral("البرنامج يسمّي أحد الخيوط (SetThreadName). عادي وما يضر.")) },
    };
    QString html = lastChance
                   ? xtr(QStringLiteral("<b style=\"color:#ff5c7a\">البرنامج طاح (crash)!</b> ما عالج الاستثناء بنفسه."))
                   : xtr(QStringLiteral("صار <b>استثناء</b> (First chance): البرنامج ممكن يعالجه بنفسه."));
    html += xtr(QStringLiteral("<br>الكود: <span dir=\"ltr\"><b>%1</b>%2</span> عند <span dir=\"ltr\">%3</span>"))
            .arg(code, name.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(name.toHtmlEscaped()), address);
    html += QStringLiteral("<br>") + explanations.value(code.toUpper(), xtr(QStringLiteral("استثناء غير شائع. شوف تفاصيله في نافذة Log وابحث عن الكود.")));
    if(lastChance)
        html += xtr(QStringLiteral("<br><span style=\"font-size:9pt\">افتح Call Stack (Alt+K) لتعرف أي دالة سببت الخطأ.</span>"));
    return html;
}

void CompanionWidget::logMessage(QByteArray message)
{
    if(!mReactions || !mEnabled || !isAvailable())
        return;
    // The debugger sends the log in batches of several lines (NUL terminated)
    QString all = QString::fromUtf8(message);
    all.remove(QChar('\0'));
    const QStringList lines = all.split(QChar('\n'), Qt::SkipEmptyParts);
    const int first = std::max(0, lines.size() - 60);
    for(int i = first; i < lines.size(); i++)
        logLine(lines[i].trimmed());
}

void CompanionWidget::logLine(const QString & text)
{
    if(text.isEmpty() || text.size() > 600)
        return;

    static const QRegularExpression exception(QStringLiteral("^(First|Last) chance exception on ([0-9A-Fa-f]+) \\(([0-9A-Fa-f]{8})(?:, ([^)]+))?\\)!"));
    static const QRegularExpression hardware(QStringLiteral("^Hardware breakpoint .* at (.+)!$"));
    static const QRegularExpression memory(QStringLiteral("^Memory breakpoint.* at (.+), exception address"));
    static const QRegularExpression breakpoint(QStringLiteral("^(.+?) breakpoint(?: \"([^\"]*)\")? at (.+)!$"));
    static const QRegularExpression exitCode(QStringLiteral("^Process stopped with exit code (.+)$"));

    QRegularExpressionMatch match = exception.match(text);
    if(match.hasMatch())
    {
        const bool last = match.captured(1) == QLatin1String("Last");
        const QString code = match.captured(3).toUpper();
        // benign first-chance noise is not worth a bubble
        if(!last && (code == QLatin1String("406D1388") || code == QLatin1String("E06D7363") || code == QLatin1String("40010006") ||
                     code == QLatin1String("4001000A")))
            return;
        queueReaction(exceptionText(last, match.captured(2), code, match.captured(4)), last ? 3 : 2, last ? Mood::Panic : Mood::Question);
        return;
    }
    match = hardware.match(text);
    if(match.hasMatch())
    {
        queueReaction(breakpointText(QStringLiteral("hardware"), match.captured(1)), 1, Mood::Alert);
        return;
    }
    match = memory.match(text);
    if(match.hasMatch())
    {
        queueReaction(breakpointText(QStringLiteral("memory"), match.captured(1)), 1, Mood::Alert);
        return;
    }
    if(text.startsWith(QStringLiteral("System breakpoint reached")))
    {
        queueReaction(xtr(QStringLiteral("هذي <b>نقطة توقف النظام</b>: ويندوز جهّز العملية والبرنامج نفسه ما بدأ بعد. اضغط <b>F9</b> لنوصل نقطة الدخول.")), 1, Mood::Info);
        return;
    }
    match = breakpoint.match(text);
    if(match.hasMatch())
    {
        const QString kind = match.captured(1) + QChar(' ') + match.captured(2);
        const QString lower = kind.toLower();
        const Mood mood = lower.contains(QStringLiteral("entry")) ? Mood::Proud : lower.contains(QStringLiteral("tls")) ? Mood::Warning : Mood::Alert;
        queueReaction(breakpointText(kind, match.captured(3)), mood == Mood::Proud ? 2 : 1, mood);
        return;
    }
    match = exitCode.match(text);
    if(match.hasMatch())
        queueReaction(xtr(QStringLiteral("البرنامج <b>انتهى</b>. كود الخروج: <span dir=\"ltr\">%1</span><br>"
                                         "تبي تعيده؟ <b>Ctrl+F2</b> يعيد التشغيل من البداية.")).arg(match.captured(1).toHtmlEscaped()), 2, Mood::Goodbye);
}
