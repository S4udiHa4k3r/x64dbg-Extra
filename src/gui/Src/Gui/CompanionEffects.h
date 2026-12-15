#pragma once

// Visual effects for the companion character (x64dbg Extra, S4udiRoot):
// an emote badge next to her head (! ? !! heart star ... dizzy note), particles
// (hearts, stars, sparks, sweat drops, dust, confetti, notes), shock-wave rings
// and a colored flash around the edges of the window.
// The layer covers the main window, ignores the mouse and hides itself when idle.

#include <QColor>
#include <QElapsedTimer>
#include <QVector>
#include <QWidget>

#include <functional>

class QTimer;

class CompanionEffects : public QWidget
{
public:
    enum class Particle
    {
        Heart,
        Star,
        Spark,
        Sweat,
        Dust,
        Confetti,
        Note
    };

    enum class Emote
    {
        None,
        Alert,     // !
        Question,  // ?
        Panic,     // !! (shaking)
        Heart,
        Star,
        Thinking,  // ...
        Dizzy,     // stars circling her head
        Note       // musical note
    };

    explicit CompanionEffects(QWidget* window);

    // Called after the layer raises itself, so the companion and her bubble stay on top.
    void setRaiseCallback(std::function<void()> callback);

    void burst(Particle kind, const QPointF & origin, int count, const QColor & color);
    void ring(const QPointF & center, const QColor & color);
    void flash(const QColor & color, int durationMs);
    // durationMs <= 0 keeps the emote until clearEmote()
    void setEmote(Emote emote, const QColor & color, const QPointF & anchor, int durationMs);
    void moveEmote(const QPointF & anchor);
    void clearEmote();
    Emote emote() const;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    struct Item
    {
        Particle kind = Particle::Spark;
        QPointF pos;
        QPointF vel;
        double age = 0.0;
        double life = 1.0;
        double size = 8.0;
        double angle = 0.0;
        double spin = 0.0;
        QColor color;
    };

    struct Ring
    {
        QPointF center;
        double age = 0.0;
        QColor color;
    };

    void start();
    void step();
    QRect effectsBounds() const;
    void drawItem(QPainter & painter, const Item & item) const;
    void drawEmote(QPainter & painter) const;

    QTimer* mTimer;
    QElapsedTimer mClock;
    qint64 mLastMs = 0;
    QVector<Item> mItems;
    QVector<Ring> mRings;
    QColor mFlashColor;
    double mFlash = 0.0;
    double mFlashSeconds = 1.0;
    bool mFlashWasActive = false;
    Emote mEmote = Emote::None;
    QColor mEmoteColor;
    QPointF mEmoteAnchor;
    double mEmoteAge = 0.0;
    double mEmoteLife = 0.0;
    QRect mDirty;
    std::function<void()> mRaise;
};
