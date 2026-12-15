// Visual effects for the companion character (x64dbg Extra, S4udiRoot).

#include "CompanionEffects.h"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRandomGenerator>
#include <QTimer>

#include <algorithm>
#include <cmath>

namespace
{
    const double kPi = 3.14159265358979;

    double randomReal(double low, double high)
    {
        return low + QRandomGenerator::global()->generateDouble() * (high - low);
    }

    QPainterPath heartPath(double size)
    {
        // centered on (0, 0), about size x size
        const double s = size / 2.0;
        QPainterPath path;
        path.moveTo(0, s * 0.9);
        path.cubicTo(-s * 1.4, -s * 0.1, -s * 0.7, -s * 1.2, 0, -s * 0.45);
        path.cubicTo(s * 0.7, -s * 1.2, s * 1.4, -s * 0.1, 0, s * 0.9);
        return path;
    }

    QPainterPath starPath(double size, int points = 5, double inner = 0.45)
    {
        QPainterPath path;
        const double outerRadius = size / 2.0;
        for(int i = 0; i < points * 2; i++)
        {
            const double radius = (i % 2) ? outerRadius * inner : outerRadius;
            const double angle = -kPi / 2 + i * kPi / points;
            const QPointF point(std::cos(angle) * radius, std::sin(angle) * radius);
            if(i == 0)
                path.moveTo(point);
            else
                path.lineTo(point);
        }
        path.closeSubpath();
        return path;
    }

    QPainterPath dropPath(double size)
    {
        const double s = size / 2.0;
        QPainterPath path;
        path.moveTo(0, -s * 1.2);
        path.cubicTo(s * 0.9, -s * 0.1, s * 0.9, s, 0, s);
        path.cubicTo(-s * 0.9, s, -s * 0.9, -s * 0.1, 0, -s * 1.2);
        return path;
    }

    QColor withAlpha(QColor color, double alpha)
    {
        color.setAlphaF(std::max(0.0, std::min(1.0, alpha)) * color.alphaF());
        return color;
    }
}

CompanionEffects::CompanionEffects(QWidget* window)
    : QWidget(window)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setFocusPolicy(Qt::NoFocus);
    mTimer = new QTimer(this);
    mTimer->setInterval(16);
    connect(mTimer, &QTimer::timeout, this, [this]()
    {
        step();
    });
    hide();
}

void CompanionEffects::setRaiseCallback(std::function<void()> callback)
{
    mRaise = std::move(callback);
}

void CompanionEffects::start()
{
    if(parentWidget())
        setGeometry(parentWidget()->rect());
    if(!isVisible())
    {
        show();
        mDirty = QRect();
    }
    raise();
    if(mRaise)
        mRaise();
    if(!mTimer->isActive())
    {
        mClock.restart();
        mLastMs = 0;
        mTimer->start();
    }
}

void CompanionEffects::burst(Particle kind, const QPointF & origin, int count, const QColor & color)
{
    static const QColor confetti[] =
    {
        QColor(255, 99, 132), QColor(255, 205, 86), QColor(75, 192, 192), QColor(54, 162, 235), QColor(153, 102, 255), QColor(120, 230, 120)
    };
    for(int i = 0; i < count; i++)
    {
        Item item;
        item.kind = kind;
        item.pos = origin + QPointF(randomReal(-10, 10), randomReal(-8, 8));
        item.color = color;
        item.angle = randomReal(0, 360);
        item.spin = randomReal(-240, 240);
        switch(kind)
        {
        case Particle::Heart:
            item.vel = QPointF(randomReal(-60, 60), randomReal(-150, -70));
            item.life = randomReal(1.1, 1.8);
            item.size = randomReal(10, 17);
            item.spin = randomReal(-40, 40);
            break;
        case Particle::Star:
        {
            const double angle = randomReal(0, 2 * kPi);
            const double speed = randomReal(90, 240);
            item.vel = QPointF(std::cos(angle) * speed, std::sin(angle) * speed - 60);
            item.life = randomReal(0.7, 1.2);
            item.size = randomReal(8, 15);
            break;
        }
        case Particle::Spark:
        {
            const double angle = randomReal(0, 2 * kPi);
            const double speed = randomReal(140, 320);
            item.vel = QPointF(std::cos(angle) * speed, std::sin(angle) * speed);
            item.life = randomReal(0.35, 0.7);
            item.size = randomReal(5, 10);
            break;
        }
        case Particle::Sweat:
            item.pos = origin + QPointF(randomReal(-22, 22), randomReal(-10, 0));
            item.vel = QPointF(randomReal(-90, 90), randomReal(-170, -80));
            item.life = randomReal(0.7, 1.1);
            item.size = randomReal(7, 11);
            item.color = QColor(120, 200, 255);
            break;
        case Particle::Dust:
            item.pos = origin + QPointF(randomReal(-24, 24), randomReal(-3, 3));
            item.vel = QPointF(randomReal(-110, 110), randomReal(-40, -10));
            item.life = randomReal(0.45, 0.8);
            item.size = randomReal(8, 16);
            item.color = QColor(170, 160, 150);
            break;
        case Particle::Confetti:
            item.vel = QPointF(randomReal(-220, 220), randomReal(-420, -220));
            item.life = randomReal(1.4, 2.2);
            item.size = randomReal(5, 9);
            item.spin = randomReal(-720, 720);
            item.color = confetti[QRandomGenerator::global()->bounded(6)];
            break;
        case Particle::Note:
            item.vel = QPointF(randomReal(-40, 40), randomReal(-90, -60));
            item.life = randomReal(1.2, 1.8);
            item.size = randomReal(13, 18);
            item.spin = 0;
            break;
        }
        item.angle = kind == Particle::Note || kind == Particle::Heart ? randomReal(-15, 15) : item.angle;
        mItems.push_back(item);
    }
    // keep the layer cheap even if events arrive in bursts
    if(mItems.size() > 240)
        mItems.erase(mItems.begin(), mItems.begin() + (mItems.size() - 240));
    start();
}

void CompanionEffects::ring(const QPointF & center, const QColor & color)
{
    Ring ring;
    ring.center = center;
    ring.color = color;
    mRings.push_back(ring);
    start();
}

void CompanionEffects::flash(const QColor & color, int durationMs)
{
    mFlashColor = color;
    mFlash = 1.0;
    mFlashSeconds = std::max(0.1, durationMs / 1000.0);
    start();
}

void CompanionEffects::setEmote(Emote emote, const QColor & color, const QPointF & anchor, int durationMs)
{
    mEmote = emote;
    mEmoteColor = color;
    mEmoteAnchor = anchor;
    mEmoteAge = 0.0;
    mEmoteLife = durationMs > 0 ? durationMs / 1000.0 : 0.0;
    if(emote != Emote::None)
        start();
}

void CompanionEffects::moveEmote(const QPointF & anchor)
{
    mEmoteAnchor = anchor;
}

void CompanionEffects::clearEmote()
{
    if(mEmote == Emote::None)
        return;
    mEmote = Emote::None;
    if(isVisible())
        update(); // wipe the badge right away
}

CompanionEffects::Emote CompanionEffects::emote() const
{
    return mEmote;
}

QRect CompanionEffects::effectsBounds() const
{
    QRectF bounds;
    for(const auto & item : mItems)
        bounds |= QRectF(item.pos.x() - item.size * 1.5, item.pos.y() - item.size * 1.5, item.size * 3, item.size * 3);
    for(const auto & ring : mRings)
        bounds |= QRectF(ring.center.x() - 110, ring.center.y() - 110, 220, 220);
    if(mEmote != Emote::None)
        bounds |= QRectF(mEmoteAnchor.x() - 44, mEmoteAnchor.y() - 44, 88, 88);
    return bounds.toAlignedRect().adjusted(-4, -4, 4, 4);
}

void CompanionEffects::step()
{
    const qint64 now = mClock.elapsed();
    const double dt = std::min(0.05, (now - mLastMs) / 1000.0);
    mLastMs = now;

    for(auto & item : mItems)
    {
        item.age += dt;
        double gravity = 0.0;
        switch(item.kind)
        {
        case Particle::Sweat:
            gravity = 620;
            break;
        case Particle::Confetti:
            gravity = 420;
            item.vel.rx() *= 0.985;
            break;
        case Particle::Star:
            gravity = 260;
            break;
        case Particle::Spark:
            gravity = 120;
            item.vel *= 0.94;
            break;
        case Particle::Dust:
            gravity = -30;
            item.vel *= 0.9;
            break;
        case Particle::Heart:
        case Particle::Note:
            gravity = -20;
            item.vel.rx() = item.vel.x() * 0.98 + std::sin(item.age * 6.0) * 4.0;
            break;
        }
        item.vel.ry() += gravity * dt;
        item.pos += item.vel * dt;
        item.angle += item.spin * dt;
    }
    mItems.erase(std::remove_if(mItems.begin(), mItems.end(), [](const Item & item)
    {
        return item.age >= item.life;
    }), mItems.end());

    for(auto & ring : mRings)
        ring.age += dt;
    mRings.erase(std::remove_if(mRings.begin(), mRings.end(), [](const Ring & ring)
    {
        return ring.age >= 0.6;
    }), mRings.end());

    if(mFlash > 0.0)
        mFlash = std::max(0.0, mFlash - dt / mFlashSeconds);

    if(mEmote != Emote::None)
    {
        mEmoteAge += dt;
        if(mEmoteLife > 0.0 && mEmoteAge >= mEmoteLife)
            mEmote = Emote::None;
    }

    const bool flashActive = mFlash > 0.0;
    const QRect bounds = effectsBounds();
    if(flashActive || mFlashWasActive)
        update();
    else
        update(mDirty.united(bounds));
    mDirty = bounds;
    mFlashWasActive = flashActive;

    if(mItems.isEmpty() && mRings.isEmpty() && !flashActive && mEmote == Emote::None)
    {
        mTimer->stop();
        hide();
    }
}

void CompanionEffects::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    if(mFlash > 0.0)
    {
        // glow along the four edges of the window
        const double thickness = std::min(width(), height()) * 0.14;
        const QColor strong = withAlpha(mFlashColor, 0.55 * mFlash);
        const QColor none = withAlpha(mFlashColor, 0.0);
        auto edge = [&](const QRectF & rect, const QPointF & from, const QPointF & to)
        {
            QLinearGradient gradient(from, to);
            gradient.setColorAt(0, strong);
            gradient.setColorAt(1, none);
            painter.fillRect(rect, gradient);
        };
        edge(QRectF(0, 0, width(), thickness), QPointF(0, 0), QPointF(0, thickness));
        edge(QRectF(0, height() - thickness, width(), thickness), QPointF(0, height()), QPointF(0, height() - thickness));
        edge(QRectF(0, 0, thickness, height()), QPointF(0, 0), QPointF(thickness, 0));
        edge(QRectF(width() - thickness, 0, thickness, height()), QPointF(width(), 0), QPointF(width() - thickness, 0));
    }

    for(const auto & ring : mRings)
    {
        const double t = ring.age / 0.6;
        const double radius = 14 + t * 95;
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(withAlpha(ring.color, 0.85 * (1.0 - t)), 4.0 * (1.0 - t) + 0.5));
        painter.drawEllipse(ring.center, radius, radius * 0.55);
    }

    for(const auto & item : mItems)
        drawItem(painter, item);

    if(mEmote != Emote::None)
        drawEmote(painter);
}

void CompanionEffects::drawItem(QPainter & painter, const Item & item) const
{
    const double t = item.age / item.life;
    const double fade = t < 0.7 ? 1.0 : 1.0 - (t - 0.7) / 0.3;
    painter.save();
    painter.translate(item.pos);
    painter.rotate(item.angle);
    painter.setPen(Qt::NoPen);
    switch(item.kind)
    {
    case Particle::Heart:
    {
        const double pulse = 1.0 + 0.12 * std::sin(item.age * 10.0);
        painter.scale(pulse, pulse);
        painter.setBrush(withAlpha(item.color, fade));
        painter.drawPath(heartPath(item.size));
        break;
    }
    case Particle::Star:
        painter.setBrush(withAlpha(item.color, fade));
        painter.drawPath(starPath(item.size));
        break;
    case Particle::Spark:
        painter.setBrush(withAlpha(item.color, fade));
        painter.drawPath(starPath(item.size, 4, 0.28));
        break;
    case Particle::Sweat:
        painter.rotate(-item.angle + std::atan2(item.vel.y(), item.vel.x()) * 180.0 / kPi - 90 + 180);
        painter.setBrush(withAlpha(item.color, fade * 0.9));
        painter.drawPath(dropPath(item.size));
        painter.setBrush(withAlpha(QColor(255, 255, 255), fade * 0.7));
        painter.drawEllipse(QPointF(-item.size * 0.15, item.size * 0.15), item.size * 0.12, item.size * 0.18);
        break;
    case Particle::Dust:
    {
        const double grow = 1.0 + t * 1.2;
        painter.setBrush(withAlpha(item.color, fade * 0.45));
        painter.drawEllipse(QPointF(0, 0), item.size * 0.5 * grow, item.size * 0.35 * grow);
        break;
    }
    case Particle::Confetti:
        painter.scale(1.0, std::fabs(std::cos(item.age * 9.0)) * 0.8 + 0.2);
        painter.setBrush(withAlpha(item.color, fade));
        painter.drawRect(QRectF(-item.size / 2, -item.size / 4, item.size, item.size / 2));
        break;
    case Particle::Note:
    {
        QFont font(QStringLiteral("Segoe UI Symbol"));
        font.setPixelSize(int(item.size));
        font.setBold(true);
        painter.setFont(font);
        painter.setPen(withAlpha(item.color, fade));
        painter.drawText(QRectF(-item.size, -item.size, item.size * 2, item.size * 2), Qt::AlignCenter,
                         QString(QChar(item.size > 15.5 ? 0x266B : 0x266A)));
        break;
    }
    }
    painter.restore();
}

void CompanionEffects::drawEmote(QPainter & painter) const
{
    const double age = mEmoteAge;
    // pop in with a little overshoot, then a soft bob
    double scale = 1.0;
    if(age < 0.14)
        scale = 1.25 * age / 0.14;
    else if(age < 0.26)
        scale = 1.25 - 0.25 * (age - 0.14) / 0.12;
    double fade = 1.0;
    if(mEmoteLife > 0.0 && mEmoteLife - age < 0.3)
        fade = std::max(0.0, (mEmoteLife - age) / 0.3);
    QPointF center = mEmoteAnchor + QPointF(0, std::sin(age * 5.0) * 2.5);
    if(mEmote == Emote::Panic)
        center += QPointF(std::sin(age * 70.0) * 2.5, 0);

    painter.save();
    painter.translate(center);
    painter.scale(scale, scale);
    painter.setOpacity(fade);

    auto badge = [&](const QString & glyph, int pixelSize)
    {
        QPainterPath bubble;
        bubble.addEllipse(QPointF(0, 0), 15, 15);
        QPainterPath tail;
        tail.moveTo(-6, 10);
        tail.lineTo(-13, 19);
        tail.lineTo(1, 13);
        tail.closeSubpath();
        bubble = bubble.united(tail);
        painter.setPen(QPen(QColor(255, 255, 255, 230), 2));
        painter.setBrush(mEmoteColor);
        painter.drawPath(bubble);
        QFont font(QStringLiteral("Segoe UI"));
        font.setPixelSize(pixelSize);
        font.setBold(true);
        painter.setFont(font);
        painter.setPen(Qt::white);
        painter.drawText(QRectF(-15, -16, 30, 30), Qt::AlignCenter, glyph);
    };

    switch(mEmote)
    {
    case Emote::Alert:
        badge(QStringLiteral("!"), 22);
        break;
    case Emote::Question:
        badge(QStringLiteral("?"), 20);
        break;
    case Emote::Panic:
        badge(QStringLiteral("!!"), 17);
        break;
    case Emote::Heart:
    {
        const double pulse = 1.0 + 0.15 * std::sin(age * 9.0);
        painter.scale(pulse, pulse);
        painter.setPen(QPen(QColor(255, 255, 255, 220), 2));
        painter.setBrush(mEmoteColor);
        painter.drawPath(heartPath(28));
        break;
    }
    case Emote::Star:
        painter.rotate(age * 90.0);
        painter.setPen(QPen(QColor(255, 255, 255, 220), 2));
        painter.setBrush(mEmoteColor);
        painter.drawPath(starPath(32));
        break;
    case Emote::Thinking:
    {
        QPainterPath cloud;
        cloud.addRoundedRect(QRectF(-20, -11, 40, 22), 11, 11);
        cloud.addEllipse(QPointF(-14, 16), 3.5, 3.5);
        cloud.addEllipse(QPointF(-19, 22), 2, 2);
        painter.setPen(QPen(withAlpha(mEmoteColor, 0.9), 1.5));
        painter.setBrush(QColor(255, 255, 255, 235));
        painter.drawPath(cloud);
        for(int i = 0; i < 3; i++)
        {
            const double phase = std::fmod(age * 2.2 - i * 0.25, 1.0);
            const double lift = phase < 0.5 ? std::sin(phase * 2 * kPi) * 3.0 : 0.0;
            painter.setPen(Qt::NoPen);
            painter.setBrush(withAlpha(mEmoteColor, 0.55 + (phase < 0.5 ? 0.45 : 0.0)));
            painter.drawEllipse(QPointF(-10 + i * 10, -lift), 3.2, 3.2);
        }
        break;
    }
    case Emote::Dizzy:
        for(int i = 0; i < 3; i++)
        {
            const double angle = age * 5.0 + i * 2 * kPi / 3;
            const QPointF point(std::cos(angle) * 26, std::sin(angle) * 8);
            painter.save();
            painter.translate(point);
            painter.rotate(age * 200);
            painter.setPen(Qt::NoPen);
            painter.setBrush(i == 1 ? QColor(255, 225, 90) : mEmoteColor);
            painter.drawPath(starPath(11));
            painter.restore();
        }
        break;
    case Emote::Note:
    {
        QFont font(QStringLiteral("Segoe UI Symbol"));
        font.setPixelSize(26);
        font.setBold(true);
        painter.setFont(font);
        painter.rotate(std::sin(age * 6.0) * 12.0);
        painter.setPen(mEmoteColor);
        painter.drawText(QRectF(-18, -18, 36, 36), Qt::AlignCenter, QString(QChar(0x266B)));
        break;
    }
    case Emote::None:
        break;
    }
    painter.restore();
}
