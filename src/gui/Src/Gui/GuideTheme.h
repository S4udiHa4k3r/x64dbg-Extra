#pragma once

// Shared theme palette for the Beginner Guide and the companion character
// (S4udiRoot). Every color is derived from the active x64dbg theme.

#include <QColor>
#include <QPixmap>
#include <QString>
#include <QStringList>

namespace GuideTheme
{
    struct GuidePalette
    {
        bool dark = true;
        QColor bg, fg, muted, card, card2, border, accent, accent2, good, warn, danger, hero, okBg, warnBg;
    };

    QColor mixColor(const QColor & a, const QColor & b, double t);
    double relativeLuminance(const QColor & color);
    double contrastRatio(const QColor & a, const QColor & b);
    QColor themeColor(const char* key);
    QColor pickAccent(const QStringList & keys, const QColor & bg, const QColor & fallback,
                      const QColor & avoid = QColor(), double minContrast = 3.0);
    GuidePalette guidePalette();

    // Picture used by the guide side column and the companion: bin/mascot/mascot.png
    QString mascotPath();
    QPixmap loadMascot();
    // Optional extra pictures next to mascot.png (walk1.png..., sit.png, talk.png)
    QPixmap loadMascotFile(const QString & fileName);
    // Cut away the empty transparent border around a picture.
    QPixmap trimTransparentPixmap(const QPixmap & pixmap);
}
