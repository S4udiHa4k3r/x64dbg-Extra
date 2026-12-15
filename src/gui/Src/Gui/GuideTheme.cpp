#include "GuideTheme.h"

#include "Configuration.h"

#include <QCoreApplication>
#include <QImage>

#include <algorithm>
#include <cmath>

namespace GuideTheme
{

    QColor mixColor(const QColor & a, const QColor & b, double t)
    {
        return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t,
                                a.greenF() + (b.greenF() - a.greenF()) * t,
                                a.blueF() + (b.blueF() - a.blueF()) * t);
    }

    double relativeLuminance(const QColor & color)
    {
        auto channel = [](double c)
        {
            return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
        };
        return 0.2126 * channel(color.redF()) + 0.7152 * channel(color.greenF()) + 0.0722 * channel(color.blueF());
    }

    double contrastRatio(const QColor & a, const QColor & b)
    {
        double la = relativeLuminance(a);
        double lb = relativeLuminance(b);
        if(la < lb)
            std::swap(la, lb);
        return (la + 0.05) / (lb + 0.05);
    }

    QColor themeColor(const char* key)
    {
        const QColor color = ConfigColor(key);
        return color.isValid() && color.alpha() > 0 ? color : QColor();
    }

    // First theme color that is colorful and readable on the background.
    QColor pickAccent(const QStringList & keys, const QColor & bg, const QColor & fallback,
                      const QColor & avoid, double minContrast)
    {
        for(const auto & key : keys)
        {
            const QColor color = themeColor(key.toLatin1().constData());
            if(!color.isValid() || color.hsvSaturationF() < 0.15)
                continue;
            if(minContrast > 0 && contrastRatio(color, bg) < minContrast)
                continue;
            if(avoid.isValid())
            {
                const int distance = std::abs(color.red() - avoid.red()) + std::abs(color.green() - avoid.green()) +
                                     std::abs(color.blue() - avoid.blue());
                if(distance < 90)
                    continue;
            }
            return color;
        }
        return fallback;
    }

    GuidePalette guidePalette()
    {
        GuidePalette p;
        p.bg = themeColor("DisassemblyBackgroundColor");
        if(!p.bg.isValid())
            p.bg = QColor(QStringLiteral("#1e1e1e"));
        p.dark = relativeLuminance(p.bg) < 0.2;

        p.fg = themeColor("AbstractTableViewTextColor");
        if(!p.fg.isValid() || contrastRatio(p.fg, p.bg) < 4.5)
            p.fg = p.dark ? QColor(QStringLiteral("#e8eaf0")) : QColor(QStringLiteral("#1b1f27"));

        p.muted = mixColor(p.fg, p.bg, 0.38);
        if(p.dark)
        {
            p.card = mixColor(p.bg, p.fg, 0.055);
            p.card2 = mixColor(p.bg, p.fg, 0.11);
        }
        else
        {
            p.card = mixColor(p.bg, QColor(Qt::white), 0.75);
            p.card2 = mixColor(p.bg, p.fg, 0.07);
        }
        p.border = mixColor(p.bg, p.fg, p.dark ? 0.18 : 0.16);

        p.accent = pickAccent({ "InstructionMnemonicColor", "LinkColor", "InstructionCallColor",
                                "InstructionGeneralRegisterColor", "HexDumpLabelColor" },
                              p.bg, p.dark ? QColor(QStringLiteral("#7aa2f7")) : QColor(QStringLiteral("#2f5fd0")));
        p.accent2 = pickAccent({ "InstructionGeneralRegisterColor", "InstructionValueColor", "InstructionCallColor",
                                 "StackLabelColor", "HexDumpLabelColor", "InstructionAddressColor" },
                               p.bg, p.dark ? QColor(QStringLiteral("#c792ea")) : QColor(QStringLiteral("#8e44ad")), p.accent);
        p.good = pickAccent({ "RegistersHighlightReadColor", "StackCspColor", "DisassemblyCipBackgroundColor",
                              "MemoryMapCipColor" },
                            p.bg, p.dark ? QColor(QStringLiteral("#7ee2a8")) : QColor(QStringLiteral("#1e8e3e")));
        p.warn = pickAccent({ "DisassemblyBookmarkBackgroundColor", "RegistersHighlightWriteColor" },
                            p.bg, QColor(QStringLiteral("#e0a030")), QColor(), 0);
        p.danger = pickAccent({ "DisassemblyBreakpointBackgroundColor", "RegistersHighlightReadWriteColor" },
                              p.bg, QColor(QStringLiteral("#e5484d")), QColor(), 0);

        p.hero = mixColor(p.card, p.accent, p.dark ? 0.16 : 0.09);
        p.okBg = mixColor(p.card, p.good, p.dark ? 0.12 : 0.10);
        p.warnBg = mixColor(p.card, p.warn, p.dark ? 0.13 : 0.22);
        return p;
    }

    QString mascotPath()
    {
        return QCoreApplication::applicationDirPath() + QStringLiteral("/../mascot/mascot.png");
    }

    QPixmap loadMascot()
    {
        const QPixmap pixmap(mascotPath());
        return pixmap.isNull() ? pixmap : trimTransparentPixmap(pixmap);
    }

    QPixmap loadMascotFile(const QString & fileName)
    {
        const QPixmap pixmap(QCoreApplication::applicationDirPath() + QStringLiteral("/../mascot/") + fileName);
        return pixmap.isNull() ? pixmap : trimTransparentPixmap(pixmap);
    }

    QPixmap trimTransparentPixmap(const QPixmap & pixmap)
    {
        const QImage image = pixmap.toImage().convertToFormat(QImage::Format_ARGB32);
        int left = image.width(), top = image.height(), right = -1, bottom = -1;
        for(int y = 0; y < image.height(); y++)
        {
            const QRgb* line = reinterpret_cast<const QRgb*>(image.constScanLine(y));
            for(int x = 0; x < image.width(); x++)
            {
                if(qAlpha(line[x]) > 24)
                {
                    left = std::min(left, x);
                    right = std::max(right, x);
                    top = std::min(top, y);
                    bottom = std::max(bottom, y);
                }
            }
        }
        if(right < left || bottom < top)
            return pixmap;
        return QPixmap::fromImage(image.copy(QRect(QPoint(left, top), QPoint(right, bottom))));
    }
}
