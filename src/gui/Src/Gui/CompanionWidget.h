#pragma once

// Companion character for x64dbg Extra (S4udiRoot).
// Walks left and right along the bottom of the main window, sits down when
// she gets bored, and opens a tip bubble that teaches the program when clicked.
// The picture is bin/mascot/mascot.png; colors follow the active theme.

#include <QPixmap>
#include <QVector>
#include <QWidget>

#include "Bridge.h"

class QMainWindow;
class QTimer;
class CompanionBubble;
class CompanionEffects;

class CompanionWidget : public QWidget
{
    Q_OBJECT

public:
    // How she reacts: emote, effects and the color of her bubble
    enum class Mood
    {
        Info,
        Alert,
        Warning,
        Question,
        Panic,
        Happy,
        Proud,
        Goodbye
    };

    explicit CompanionWidget(QMainWindow* window);

    bool isAvailable() const;
    bool companionEnabled() const;
    bool reactionsEnabled() const;

    // Let other parts of the program say something through the companion (e.g. Recon results).
    static void say(const QString & html, Mood mood = Mood::Info);

public slots:
    void setCompanionEnabled(bool enabled);
    void showTip();
    void setReactionsEnabled(bool enabled);

signals:
    void openGuideRequested();
    void explainRequested();
    void basicsRequested();
    void reconRequested();
    void enabledChanged(bool enabled);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void enterEvent(QEvent* event) override;
    void leaveEvent(QEvent* event) override;

private slots:
    void tick();
    void themeChanged();
    void logMessage(QByteArray message);
    void react();
    void debugStateChanged(DBGSTATE state);
    void bodyTick();

private:
    enum class State
    {
        Walking,
        Resting,
        SittingDown,
        Sitting,
        StandingUp,
        Talking,
        Dragged,
        Falling
    };

    void setState(State state);
    void scheduleNext(int minMs, int maxMs);
    void decideNext();
    void reposition();
    void updateMask();
    int groundY() const;
    QString nextTipText();
    void closeBubble();
    void showBubble(const QString & html, bool reaction, Mood mood = Mood::Info);
    void queueReaction(const QString & html, int priority, Mood mood = Mood::Info);
    void playMood(Mood mood);
    QColor moodColor(Mood mood) const;
    QPointF headAnchor() const;
    QPointF bodyCenter() const;
    QPointF feet() const;
    void startBodyFx();
    void startDrag();
    void land();
    void hop();
    QPixmap prepareSprite(const QPixmap & source, qreal ratio) const;
    const QPixmap & currentSprite() const;
    int currentSink() const;
    void logLine(const QString & text);
    QString breakpointText(const QString & kind, const QString & where) const;
    QString exceptionText(bool lastChance, const QString & address, const QString & code, const QString & name) const;

    QMainWindow* mWindow;
    QTimer* mTimer;
    QTimer* mDecision;
    CompanionBubble* mBubble = nullptr;
    QPixmap mSprite;
    QPixmap mSpriteMirrored;
    QVector<QPixmap> mWalk;
    QVector<QPixmap> mWalkMirrored;
    QPixmap mSit;
    QPixmap mSitMirrored;
    QPixmap mTalk;
    QPixmap mTalkMirrored;
    QTimer* mReactionTimer;
    QString mPendingReaction;
    int mPendingPriority = 0;
    Mood mPendingMood = Mood::Info;
    CompanionEffects* mEffects = nullptr;
    QTimer* mBodyTimer = nullptr;
    QTimer* mThinkTimer = nullptr;
    double mSquash = 1.0;       // vertical scale (squash and stretch), springs back to 1
    double mSquashVelocity = 0.0;
    int mShake = 0;             // frames of shaking left
    double mWave = 0.0;         // seconds of waving left
    double mSwing = 0.0;        // degrees, while being carried
    bool mPressed = false;
    bool mDragMoved = false;
    QPoint mPressGlobal;
    QPoint mGrabOffset;
    QPointF mDragVelocity;
    QPoint mLastDragPos;
    qint64 mLastDragMs = 0;
    double mY = 0.0;
    double mVelX = 0.0;
    double mVelY = 0.0;
    double mFallStartY = 0.0;
    int mBounces = 0;
    int mPauseCount = 0;
    int mRunningTicks = 0;
    bool mReady = false;
    qint64 mLastReactionMs = 0;
    bool mReactions = true;
    int mHopFrame = 0;
    int mWalkFrame = 0;
    State mState = State::Resting;
    bool mEnabled = true;
    bool mHovered = false;
    bool mTalkAfterStanding = false;
    int mDirection = 1;
    double mX = 40.0;
    double mWalkLeft = 0.0;
    double mPhase = 0.0;
    double mSitAmount = 0.0;    // 0 = standing, 1 = fully sat down
    qint64 mWalkedMs = 0;       // walking time since last rest (boredom)
    qint64 mBoredAfterMs = 30000;
    int mTipIndex = 0;
    int mZzz = 0;
};
