// Theme Studio, theme-from-image and quick theme switcher (x64dbg Extra, S4udiRoot).

#include "ThemeStudio.h"
#include "XLang.h"

#include "Configuration.h"
#include "GuideTheme.h"

#include <QApplication>
#include <QColorDialog>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRegularExpression>
#include <QStyledItemDelegate>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>

#include <cmath>

namespace ThemeEngine
{
    namespace
    {
        QColor mix(const QColor & a, const QColor & b, double t)
        {
            auto channel = [t](int x, int y)
            {
                return std::max(0, std::min(255, int(std::lround(x + (y - x) * t))));
            };
            return QColor(channel(a.red(), b.red()), channel(a.green(), b.green()), channel(a.blue(), b.blue()));
        }

        Palette make(const char* const values[RoleCount])
        {
            Palette palette;
            for(int i = 0; i < RoleCount; i++)
                palette[i] = QColor(QString::fromLatin1(values[i]));
            return palette;
        }

        // Same mapping as tools/generate-themes.py (Dark theme color -> palette role)
        QMap<QString, QColor> buildMap(const Palette & p)
        {
            QMap<QString, QColor> m;
            m["#000000"] = mix(p[Bg0], QColor(0, 0, 0), 0.5);
            m["#111111"] = p[Bg0];
            m["#212121"] = p[Bg];
            m["#222222"] = p[Bg];
            m["#282828"] = mix(p[Bg], p[Bg1], 0.5);
            m["#2A2B2F"] = mix(p[Bg], p[Bg1], 0.6);
            m["#2C2C38"] = mix(p[Bg], p[Blue], 0.12);
            m["#313131"] = p[Bg1];
            m["#383838"] = mix(p[Bg1], p[Bg2], 0.5);
            m["#414141"] = p[Bg2];
            m["#424242"] = p[Bg2];
            m["#454545"] = mix(p[Bg2], p[Bg3], 0.4);
            m["#4A4A4A"] = mix(p[Bg2], p[Bg3], 0.7);
            m["#515151"] = p[Bg3];
            m["#58595A"] = mix(p[Bg3], p[Border], 0.35);
            m["#5F5F5F"] = mix(p[Bg3], p[Border], 0.6);
            m["#646464"] = mix(p[Bg3], p[Border], 0.75);
            m["#717171"] = p[Border];
            m["#787876"] = mix(p[Border], p[Dim], 0.15);
            m["#808080"] = mix(p[Border], p[Dim], 0.4);
            m["#878787"] = mix(p[Border], p[Dim], 0.55);
            m["#909090"] = mix(p[Border], p[Dim], 0.7);
            m["#A0A0A0"] = p[Dim];
            m["#A8A8A8"] = mix(p[Dim], p[Fg], 0.2);
            m["#C0C0C0"] = mix(p[Dim], p[Fg], 0.6);
            m["#C8C8C8"] = mix(p[Dim], p[Fg], 0.7);
            m["#E0E0E0"] = p[Fg];
            m["#F0F0F0"] = mix(p[Fg], p[Bright], 0.5);
            m["#FFFFFF"] = p[Bright];
            m["#89A2F6"] = p[Blue];
            m["#0000FF"] = p[Blue];
            m["#B794F6"] = p[Purple];
            m["#000080"] = p[Purple];
            m["#F55F86"] = p[Pink];
            m["#F88478"] = p[Orange];
            m["#B3F575"] = p[Green];
            m["#A6F93E"] = p[Green];
            m["#93EE62"] = p[Green];
            m["#00FF00"] = p[Green];
            m["#00DD00"] = p[Green];
            m["#88B857"] = mix(p[Green], p[Bg], 0.2);
            m["#008000"] = mix(p[Green], p[Bg], 0.4);
            m["#E1EA76"] = p[Yellow];
            m["#E6E976"] = p[Yellow];
            m["#FFFF00"] = p[Yellow];
            m["#969600"] = mix(p[Yellow], p[Bg], 0.4);
            m["#828229"] = mix(p[Yellow], p[Bg], 0.5);
            m["#5C4A00"] = mix(p[Yellow], p[Bg], 0.7);
            m["#EF5350"] = p[Red];
            m["#C60000"] = p[Red];
            m["#DD0000"] = p[Red];
            m["#FF0000"] = p[Red];
            m["#C54441"] = mix(p[Red], p[Bg], 0.2);
            m["#AA0000"] = mix(p[Red], p[Bg], 0.3);
            m["#AA3A38"] = mix(p[Red], p[Bg], 0.35);
            m["#913230"] = mix(p[Red], p[Bg], 0.45);
            m["#C24000"] = mix(mix(p[Orange], p[Red], 0.5), p[Bg], 0.25);
            return m;
        }

        QString recolor(const QString & text, const QMap<QString, QColor> & map)
        {
            static const QRegularExpression hex(QStringLiteral("#[0-9A-Fa-f]{6}\\b"));
            QString result;
            result.reserve(text.size());
            int last = 0;
            auto it = hex.globalMatch(text);
            while(it.hasNext())
            {
                const auto match = it.next();
                result += text.midRef(last, match.capturedStart() - last);
                const QString key = match.captured(0).toUpper();
                result += map.contains(key) ? map.value(key).name().toUpper() : match.captured(0);
                last = match.capturedEnd();
            }
            result += text.midRef(last);
            return result;
        }

        QString readText(const QString & path)
        {
            QFile file(path);
            if(!file.open(QIODevice::ReadOnly | QIODevice::Text))
                return QString();
            QTextStream stream(&file);
            stream.setCodec("UTF-8");
            return stream.readAll();
        }

        bool writeText(const QString & path, const QString & text)
        {
            QFile file(path);
            if(!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
                return false;
            file.write(text.toUtf8());
            return true;
        }

        QMap<QString, QString> readColorsIni(const QString & path)
        {
            QMap<QString, QString> values;
            const QStringList lines = readText(path).split(QChar('\n'));
            bool inColors = false;
            for(QString line : lines)
            {
                line = line.trimmed();
                if(line.startsWith(QChar('[')))
                {
                    inColors = line.compare(QStringLiteral("[Colors]"), Qt::CaseInsensitive) == 0;
                    continue;
                }
                const int equals = line.indexOf(QChar('='));
                if(inColors && equals > 0)
                    values.insert(line.left(equals).trimmed(), line.mid(equals + 1).trimmed());
            }
            return values;
        }

        bool copyDirectory(const QString & source, const QString & target)
        {
            QDir().mkpath(target);
            QDirIterator it(source, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
            const QDir sourceDir(source);
            while(it.hasNext())
            {
                const QString path = it.next();
                const QString relative = sourceDir.relativeFilePath(path);
                const QString destination = target + QChar('/') + relative;
                if(it.fileInfo().isDir())
                    QDir().mkpath(destination);
                else
                {
                    QFile::remove(destination);
                    if(!QFile::copy(path, destination))
                        return false;
                }
            }
            return true;
        }

        double hueDistance(double a, double b)
        {
            const double d = std::fabs(a - b);
            return std::min(d, 360.0 - d);
        }

        QColor hsv(double hue, double saturation, double value)
        {
            hue = std::fmod(hue + 360.0, 360.0);
            return QColor::fromHsvF(hue / 360.0, std::max(0.0, std::min(1.0, saturation)), std::max(0.0, std::min(1.0, value)));
        }
    }

    QString roleKey(int role)
    {
        static const char* const keys[RoleCount] =
        {
            "bg0", "bg", "bg1", "bg2", "bg3", "border", "dim", "fg", "bright",
            "blue", "purple", "pink", "orange", "green", "yellow", "red"
        };
        return QString::fromLatin1(keys[role]);
    }

    QString roleLabel(int role)
    {
        static const char16_t* const labels[RoleCount] =
        {
            u"أعمق خلفية (Bg0)", u"الخلفية (Bg)", u"اللوحات (Bg1)", u"التحديد (Bg2)", u"العناصر البارزة (Bg3)",
            u"الحدود (Border)", u"نص خافت (Dim)", u"النص (Text)", u"نص ساطع (Bright)",
            u"التعليمات والروابط (Accent 1)", u"المسجلات والتسميات (Accent 2)", u"call / jmp / ret (Accent 3)",
            u"القيم والعناوين (Accent 4)", u"مكان التنفيذ CIP (Green)", u"العلامات (Yellow)", u"نقاط التوقف (Red)"
        };
        return xtr(QString::fromUtf16(labels[role]));
    }

    QVector<QPair<QString, Palette>> presets()
    {
        struct Preset
        {
            const char* name;
            const char* values[RoleCount];
        };
        static const Preset list[] =
        {
            { "x64dbg Extra", { "#07080F", "#0C0E1A", "#131628", "#1E2340", "#262C4F", "#3B4372", "#8E97C2", "#E4E8FF", "#FFFFFF", "#00D4FF", "#A78BFF", "#FF4FD8", "#FFB45C", "#3DFFA8", "#FFE45C", "#FF3D6E" } },
            { "Aurora", { "#090E1A", "#0F1626", "#16203A", "#1F2C4D", "#283863", "#3A4E85", "#93A4C8", "#E6ECFF", "#FFFFFF", "#5EEAD4", "#C084FC", "#F472B6", "#FDBA74", "#4ADE80", "#FDE68A", "#FB7185" } },
            { "Dracula", { "#1E1F29", "#282A36", "#313343", "#44475A", "#4D5066", "#6272A4", "#A9AFCF", "#F8F8F2", "#FFFFFF", "#8BE9FD", "#BD93F9", "#FF79C6", "#FFB86C", "#50FA7B", "#F1FA8C", "#FF5555" } },
            { "Nord", { "#242933", "#2E3440", "#3B4252", "#434C5E", "#4C566A", "#616E88", "#9AA5B8", "#ECEFF4", "#FFFFFF", "#81A1C1", "#B48EAD", "#88C0D0", "#D08770", "#A3BE8C", "#EBCB8B", "#BF616A" } },
            { "Monokai", { "#1E1F1C", "#272822", "#31322B", "#3E3D32", "#49483E", "#75715E", "#A59F85", "#F8F8F2", "#FFFFFF", "#66D9EF", "#AE81FF", "#F92672", "#FD971F", "#A6E22E", "#E6DB74", "#F44747" } },
            { "Gruvbox Dark", { "#1D2021", "#282828", "#32302F", "#3C3836", "#504945", "#665C54", "#A89984", "#EBDBB2", "#FBF1C7", "#83A598", "#D3869B", "#FB4934", "#FE8019", "#B8BB26", "#FABD2F", "#E0443A" } },
            { "Solarized Dark", { "#00212B", "#002B36", "#073642", "#0E4A5A", "#1B5566", "#586E75", "#839496", "#E4DDC8", "#FDF6E3", "#268BD2", "#6C71C4", "#D33682", "#CB4B16", "#859900", "#B58900", "#DC322F" } },
            { "Tokyo Night", { "#16161E", "#1A1B26", "#24283B", "#2F3549", "#3B4261", "#565F89", "#9AA5CE", "#C0CAF5", "#FFFFFF", "#7AA2F7", "#BB9AF7", "#F7768E", "#FF9E64", "#9ECE6A", "#E0AF68", "#DB4B4B" } },
            { "Catppuccin Mocha", { "#11111B", "#1E1E2E", "#2A2B3C", "#313244", "#45475A", "#6C7086", "#A6ADC8", "#CDD6F4", "#FFFFFF", "#89B4FA", "#CBA6F7", "#F5C2E7", "#FAB387", "#A6E3A1", "#F9E2AF", "#F38BA8" } },
            { "One Dark", { "#1B1D23", "#282C34", "#2F343F", "#3E4451", "#4B5263", "#5C6370", "#9DA5B4", "#DCDFE4", "#FFFFFF", "#61AFEF", "#C678DD", "#E06C75", "#D19A66", "#98C379", "#E5C07B", "#BE5046" } },
            { "Matrix Hacker", { "#000000", "#030A04", "#071409", "#0E2A12", "#133617", "#1F6B2A", "#4FBF62", "#A8FFB4", "#E0FFE4", "#00FF9C", "#B4FF6B", "#00E5FF", "#E8FF73", "#39FF14", "#FFF35C", "#FF3B3B" } },
            { "Crimson Forensics", { "#0B0506", "#140A0B", "#1E0F11", "#33171A", "#3F1D21", "#6B2E35", "#B08A8E", "#F0DADC", "#FFFFFF", "#FF7B7B", "#FFB3A7", "#FF2E4C", "#FFA552", "#6EF0B0", "#FFD166", "#FF1744" } },
            { "Cyber Blue", { "#050B14", "#0A1422", "#0F1D30", "#17304D", "#1E3A5C", "#2F5A85", "#8AA8C8", "#D6E6FF", "#FFFFFF", "#4FC3F7", "#9D8CFF", "#FF6AD5", "#FFB454", "#3DFFB5", "#FFE66D", "#FF4D6D" } },
            { "High Contrast", { "#000000", "#000000", "#0D0D0D", "#1F3A5F", "#333333", "#8A8A8A", "#C8C8C8", "#FFFFFF", "#FFFFFF", "#00BFFF", "#FF80FF", "#FF6E6E", "#FFB000", "#00FF00", "#FFFF00", "#FF2020" } },
        };
        QVector<QPair<QString, Palette>> result;
        for(const auto & preset : list)
            result.push_back({ QString::fromLatin1(preset.name), make(preset.values) });
        // Themes saved from Theme Studio
        for(const QString & theme : installedThemes())
        {
            Palette palette;
            bool known = false;
            for(const auto & item : result)
                known = known || item.first == theme;
            if(!known && loadSavedPalette(theme, palette))
                result.push_back({ theme, palette });
        }
        return result;
    }

    Palette fromImage(const QImage & source)
    {
        const QImage image = source.convertToFormat(QImage::Format_ARGB32).scaled(220, 220, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        // 36 hue buckets of 10 degrees, weighted by colorfulness
        double weight[36] = {};
        double hueSum[36] = {};
        double satSum[36] = {};
        double tintWeight[36] = {};
        double totalWeight = 0.0;
        double saturationTotal = 0.0;
        int pixels = 0;
        for(int y = 0; y < image.height(); y++)
        {
            const QRgb* line = reinterpret_cast<const QRgb*>(image.constScanLine(y));
            for(int x = 0; x < image.width(); x++)
            {
                if(qAlpha(line[x]) < 128)
                    continue;
                const QColor color(line[x]);
                const double h = color.hsvHueF() * 360.0;
                const double s = color.hsvSaturationF();
                const double v = color.valueF();
                pixels++;
                saturationTotal += s;
                if(h < 0 || s < 0.12 || v < 0.15)
                    continue;
                const int bucket = std::min(35, int(h / 10.0));
                tintWeight[bucket] += 1.0;
                if(s < 0.28)
                    continue;
                const double w = s * v * v;
                weight[bucket] += w;
                hueSum[bucket] += h * w;
                satSum[bucket] += s * w;
                totalWeight += w;
            }
        }

        auto peak = [&](const QVector<double> & excluded)
        {
            int best = -1;
            for(int i = 0; i < 36; i++)
            {
                bool skip = false;
                for(double hue : excluded)
                    skip = skip || hueDistance(i * 10.0 + 5.0, hue) < 45.0;
                if(!skip && weight[i] > 0 && (best < 0 || weight[i] > weight[best]))
                    best = i;
            }
            return best;
        };
        auto bucketHue = [&](int bucket)
        {
            return hueSum[bucket] / weight[bucket];
        };

        int tintBucket = 0;
        for(int i = 1; i < 36; i++)
            if(tintWeight[i] > tintWeight[tintBucket])
                tintBucket = i;
        const double averageSaturation = pixels ? saturationTotal / pixels : 0.0;

        const int primaryBucket = peak({});
        const double primary = primaryBucket >= 0 ? bucketHue(primaryBucket) : 215.0;
        const double primarySat = primaryBucket >= 0 ? std::max(0.6, std::min(0.9, satSum[primaryBucket] / weight[primaryBucket])) : 0.65;
        const int secondaryBucket = peak({ primary });
        const bool hasSecondary = secondaryBucket >= 0 && weight[secondaryBucket] > totalWeight * 0.04;
        const double secondary = hasSecondary ? bucketHue(secondaryBucket) : primary + 45.0;

        const double baseHue = primaryBucket >= 0 ? primary : tintBucket * 10.0 + 5.0;
        const double baseSat = std::max(0.14, std::min(0.42, averageSaturation * 0.8 + 0.12));

        Palette p;
        p[Bg0] = hsv(baseHue, baseSat, 0.045);
        p[Bg] = hsv(baseHue, baseSat, 0.075);
        p[Bg1] = hsv(baseHue, baseSat, 0.115);
        p[Bg2] = hsv(baseHue, baseSat * 0.95, 0.18);
        p[Bg3] = hsv(baseHue, baseSat * 0.9, 0.23);
        p[Border] = hsv(baseHue, baseSat * 0.85, 0.4);
        p[Dim] = hsv(baseHue, baseSat * 0.35, 0.72);
        p[Fg] = hsv(baseHue, baseSat * 0.14, 0.93);
        p[Bright] = hsv(baseHue, baseSat * 0.05, 1.0);
        p[Blue] = hsv(primary, primarySat, 0.97);
        p[Purple] = hsv(secondary, std::max(0.45, primarySat * 0.8), 0.95);
        p[Pink] = hsv(primary + (hueDistance(primary, secondary) > 60 ? -35.0 : 40.0), primarySat * 0.85, 0.98);
        p[Orange] = hsv(30.0, std::max(0.5, primarySat * 0.75), 0.98);
        p[Green] = hsv(145.0, std::max(0.5, primarySat * 0.7), 0.92);
        p[Yellow] = hsv(52.0, std::max(0.5, primarySat * 0.7), 0.98);
        p[Red] = hsv(352.0, std::max(0.6, primarySat), 0.97);
        return p;
    }

    QString themesDirectory()
    {
        return QDir(QCoreApplication::applicationDirPath() + QStringLiteral("/../themes")).absolutePath();
    }

    QStringList installedThemes()
    {
        QStringList themes = { QStringLiteral("Default") };
        QDir dir(themesDirectory());
        for(const QString & name : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase))
            if(name != QLatin1String("Default") && QFileInfo::exists(dir.filePath(name + QStringLiteral("/style.css"))))
                themes << name;
        return themes;
    }

    QColor mappedColor(const Palette & palette, const QString & key)
    {
        static QMap<QString, QString> dark;
        if(dark.isEmpty())
            dark = readColorsIni(themesDirectory() + QStringLiteral("/Dark/style.ini"));
        const QString value = dark.value(key).toUpper();
        const auto map = buildMap(palette);
        if(map.contains(value))
            return map.value(value);
        return value.isEmpty() ? palette[Fg] : QColor(value);
    }

    bool generateTheme(const QString & name, const Palette & palette, QString* error)
    {
        const QString root = themesDirectory();
        const QString source = root + QStringLiteral("/Dark");
        const QString target = root + QChar('/') + name;
        if(!QFileInfo::exists(source + QStringLiteral("/style.css")))
        {
            if(error)
                *error = xtr(QStringLiteral("The built-in Dark theme was not found in %1")).arg(QDir::toNativeSeparators(source));
            return false;
        }
        if(!copyDirectory(source, target))
        {
            if(error)
                *error = xtr(QStringLiteral("Could not copy the Dark theme to %1")).arg(QDir::toNativeSeparators(target));
            return false;
        }
        const auto map = buildMap(palette);
        for(const QString & fileName : { QStringLiteral("style.css"), QStringLiteral("style.ini") })
        {
            QString text = recolor(readText(source + QChar('/') + fileName), map);
            if(fileName == QLatin1String("style.css"))
            {
                text.replace(QRegularExpression(QStringLiteral("color:\\s*white;")), QStringLiteral("color: %1;").arg(palette[Bright].name()));
                text.replace(QRegularExpression(QStringLiteral("color:\\s*grey;")), QStringLiteral("color: %1;").arg(palette[Dim].name()));
            }
            if(!writeText(target + QChar('/') + fileName, text))
            {
                if(error)
                    *error = xtr(QStringLiteral("Could not write %1")).arg(fileName);
                return false;
            }
        }
        QString index = readText(source + QStringLiteral("/index.theme"));
        index.replace(QRegularExpression(QStringLiteral("(?m)^Name=.*$")), QStringLiteral("Name=") + name);
        index.replace(QRegularExpression(QStringLiteral("(?m)^Comment=.*$")), xtr(QStringLiteral("Comment=%1 (Theme Studio, x64dbg Extra)")).arg(name));
        writeText(target + QStringLiteral("/index.theme"), index);

        QString saved = QStringLiteral("[Palette]\n");
        for(int i = 0; i < RoleCount; i++)
            saved += roleKey(i) + QChar('=') + palette[i].name().toUpper() + QChar('\n');
        writeText(target + QStringLiteral("/palette.ini"), saved);
        return true;
    }

    bool loadSavedPalette(const QString & name, Palette & palette)
    {
        const QString text = readText(themesDirectory() + QChar('/') + name + QStringLiteral("/palette.ini"));
        if(text.isEmpty())
            return false;
        int found = 0;
        for(const QString & raw : text.split(QChar('\n')))
        {
            const QString line = raw.trimmed();
            const int equals = line.indexOf(QChar('='));
            if(equals <= 0)
                continue;
            const QString key = line.left(equals).trimmed();
            for(int i = 0; i < RoleCount; i++)
            {
                if(roleKey(i) == key)
                {
                    palette[i] = QColor(line.mid(equals + 1).trimmed());
                    found++;
                }
            }
        }
        return found == RoleCount;
    }

    QVector<QColor> themeSwatch(const QString & name)
    {
        static const char* const keys[] =
        {
            "DisassemblyBackgroundColor", "AbstractTableViewTextColor", "InstructionMnemonicColor", "InstructionCallColor",
            "InstructionGeneralRegisterColor", "InstructionValueColor", "DisassemblyCipBackgroundColor"
        };
        QVector<QColor> swatch;
        if(name == QLatin1String("Default"))
        {
            for(const char* key : keys)
                swatch << Config()->defaultColors.value(QString::fromLatin1(key));
            return swatch;
        }
        const auto values = readColorsIni(themesDirectory() + QChar('/') + name + QStringLiteral("/style.ini"));
        for(const char* key : keys)
        {
            const QString value = values.value(QString::fromLatin1(key));
            swatch << (value.isEmpty() ? Config()->defaultColors.value(QString::fromLatin1(key)) : QColor(value));
        }
        return swatch;
    }
}

using namespace ThemeEngine;

// ---------------------------------------------------------------------------
// Live preview of a palette: a small mock of the CPU view
// ---------------------------------------------------------------------------
ThemePreview::ThemePreview(QWidget* parent)
    : QWidget(parent)
{
    setMinimumSize(640, 330);
}

void ThemePreview::setThemePalette(const Palette & palette)
{
    mPalette = palette;
    update();
}

void ThemePreview::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    auto c = [this](const char* key)
    {
        return mappedColor(mPalette, QString::fromLatin1(key));
    };
    const QColor window = mPalette[Bg];
    painter.fillRect(rect(), mPalette[Bg0]);

    // Tab bar
    const int tabHeight = 26;
    painter.fillRect(QRect(0, 0, width(), tabHeight), mPalette[Bg1]);
    const char* const tabs[] = { "CPU", "Beginner Guide", "Malware Analyzer", "Memory Map" };
    QFont uiFont(QStringLiteral("Segoe UI"), 9);
    painter.setFont(uiFont);
    int x = 6;
    for(int i = 0; i < 4; i++)
    {
        const QString text = QString::fromLatin1(tabs[i]);
        const int w = painter.fontMetrics().horizontalAdvance(text) + 22;
        const QRect tab(x, 3, w, tabHeight - 3);
        painter.fillRect(tab, i == 0 ? window : mPalette[Bg2]);
        if(i == 0)
            painter.fillRect(QRect(tab.left(), tab.top(), tab.width(), 2), mPalette[Blue]);
        painter.setPen(i == 0 ? mPalette[Bright] : mPalette[Dim]);
        painter.drawText(tab, Qt::AlignCenter, text);
        x += w + 3;
    }

    // Disassembly
    QFont code(QStringLiteral("Cascadia Mono"), 9);
    if(!QFontInfo(code).exactMatch())
        code = QFont(QStringLiteral("Consolas"), 9);
    const QFontMetrics fm(code);
    const int registersWidth = fm.horizontalAdvance(QStringLiteral("RAX  0000000000000000")) + 24;
    const QRect disasm(0, tabHeight, width() - registersWidth, height() - tabHeight);
    painter.fillRect(disasm, c("DisassemblyBackgroundColor"));
    painter.setFont(code);
    const int rowHeight = fm.height() + 4;

    struct Token
    {
        const char* text;
        const char* key;
    };
    struct Row
    {
        const char* address;
        const char* bytes;
        QVector<Token> tokens;
        int kind; // 0 normal, 1 cip, 2 breakpoint, 3 selected
    };
    const QVector<Row> rows =
    {
        { "00007FF61A2B1000", "48 83 EC 28", { { "sub ", "InstructionMnemonicColor" }, { "rsp", "InstructionGeneralRegisterColor" }, { ",", "InstructionCommaColor" }, { "28", "InstructionValueColor" } }, 0 },
        { "00007FF61A2B1004", "E8 37 00 00 00", { { "call ", "InstructionCallColor" }, { "app.init", "InstructionAddressColor" } }, 2 },
        { "00007FF61A2B1009", "85 C0", { { "test ", "InstructionMnemonicColor" }, { "eax", "InstructionGeneralRegisterColor" }, { ",", "InstructionCommaColor" }, { "eax", "InstructionGeneralRegisterColor" } }, 1 },
        { "00007FF61A2B100B", "74 0F", { { "je ", "InstructionConditionalJumpColor" }, { "app.7FF61A2B101C", "InstructionAddressColor" } }, 0 },
        { "00007FF61A2B100D", "48 8D 0D EC 1F 00 00", { { "lea ", "InstructionMnemonicColor" }, { "rcx", "InstructionGeneralRegisterColor" }, { ",", "InstructionCommaColor" }, { "qword ptr ", "InstructionMemorySizeColor" }, { "ds:", "InstructionMemorySegmentColor" }, { "[7FF61A2B3000]", "InstructionValueColor" } }, 3 },
        { "00007FF61A2B1014", "FF 15 E6 2F 00 00", { { "call ", "InstructionCallColor" }, { "qword ptr ", "InstructionMemorySizeColor" }, { "[<MessageBoxA>]", "InstructionAddressColor" } }, 0 },
        { "00007FF61A2B101A", "33 C0", { { "xor ", "InstructionMnemonicColor" }, { "eax", "InstructionGeneralRegisterColor" }, { ",", "InstructionCommaColor" }, { "eax", "InstructionGeneralRegisterColor" } }, 0 },
        { "00007FF61A2B101C", "90", { { "nop", "InstructionNopColor" } }, 0 },
        { "00007FF61A2B101D", "C3", { { "ret", "InstructionRetColor" } }, 0 },
    };
    int y = disasm.top() + 6;
    const int addressX = 10;
    const int bytesX = addressX + fm.horizontalAdvance(QStringLiteral("00007FF61A2B1000")) + 12;
    const int codeX = bytesX + fm.horizontalAdvance(QStringLiteral("48 8D 0D EC 1F 00")) + 10;
    for(const auto & row : rows)
    {
        const QRect line(disasm.left(), y, disasm.width(), rowHeight);
        if(row.kind == 3)
            painter.fillRect(line, c("DisassemblySelectionColor"));
        const QRect addressRect(addressX - 4, y, bytesX - addressX - 6, rowHeight);
        if(row.kind == 1)
            painter.fillRect(addressRect, c("DisassemblyCipBackgroundColor"));
        else if(row.kind == 2)
            painter.fillRect(addressRect, c("DisassemblyBreakpointBackgroundColor"));
        painter.setPen(row.kind == 1 ? c("DisassemblyCipColor") : row.kind == 2 ? c("DisassemblyBreakpointColor") : c("DisassemblyAddressColor"));
        painter.drawText(QPoint(addressX, y + fm.ascent() + 2), QString::fromLatin1(row.address));
        painter.setPen(c("DisassemblyBytesColor"));
        painter.drawText(QPoint(bytesX, y + fm.ascent() + 2), QString::fromLatin1(row.bytes));
        int tx = codeX;
        for(const auto & token : row.tokens)
        {
            painter.setPen(c(token.key));
            const QString text = QString::fromLatin1(token.text);
            painter.drawText(QPoint(tx, y + fm.ascent() + 2), text);
            tx += fm.horizontalAdvance(text);
        }
        y += rowHeight;
    }
    painter.setPen(c("DisassemblyCommentColor"));
    painter.drawText(QPoint(codeX, y + fm.ascent() + 8), xtr(QStringLiteral("; \"Hello from x64dbg Extra\"")));

    // Registers
    const QRect regs(disasm.right() + 1, tabHeight, width() - disasm.width(), height() - tabHeight);
    painter.fillRect(regs, c("RegistersBackgroundColor"));
    painter.fillRect(QRect(regs.left(), regs.top(), 1, regs.height()), mPalette[Border]);
    const char* const names[] = { "RAX", "RBX", "RCX", "RDX", "RSP", "RIP" };
    const char* const values[] = { "0000000000000001", "0000000000000000", "00007FF61A2B3000", "0000000000000000", "000000E5C1AFF8D8", "00007FF61A2B1009" };
    y = regs.top() + 8;
    for(int i = 0; i < 6; i++)
    {
        painter.setPen(c("RegistersLabelColor"));
        painter.drawText(QPoint(regs.left() + 10, y + fm.ascent()), QString::fromLatin1(names[i]));
        painter.setPen(i == 2 || i == 5 ? c("RegistersModifiedColor") : c("RegistersColor"));
        painter.drawText(QPoint(regs.left() + 10 + fm.horizontalAdvance(QStringLiteral("RAX  ")), y + fm.ascent()), QString::fromLatin1(values[i]));
        y += rowHeight;
    }
    painter.setFont(uiFont);
    painter.setPen(mPalette[Dim]);
    painter.drawText(QRect(regs.left() + 10, height() - 26, regs.width() - 20, 20), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("Preview"));
}

// ---------------------------------------------------------------------------
// Theme Studio
// ---------------------------------------------------------------------------
namespace
{
    void paintSwatch(QPushButton* button, const QColor & color)
    {
        const QColor text = color.lightnessF() > 0.55 ? QColor(20, 20, 20) : QColor(245, 245, 245);
        button->setStyleSheet(QStringLiteral("QPushButton { background-color: %1; color: %2; border: 1px solid #808080; border-radius: 4px; padding: 5px 8px; text-align: left; }"
                                             "QPushButton:hover { border: 2px solid %2; }").arg(color.name(), text.name()));
        button->setText(color.name().toUpper());
    }
}

ThemeStudioDialog::ThemeStudioDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Theme Studio — x64dbg Extra"));
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);
    resize(1080, 560);

    auto* root = new QHBoxLayout(this);
    auto* left = new QVBoxLayout();

    auto* startRow = new QHBoxLayout();
    startRow->addWidget(new QLabel(tr("Start from:"), this));
    mPreset = new QComboBox(this);
    mPresets = presets();
    for(const auto & preset : mPresets)
        mPreset->addItem(preset.first);
    startRow->addWidget(mPreset, 1);
    left->addLayout(startRow);

    auto* imageRow = new QHBoxLayout();
    auto* imageButton = new QPushButton(tr("Theme from image..."), this);
    imageButton->setToolTip(tr("Extract the main colors of any picture (wallpaper, logo, character) and build a matching dark theme."));
    auto* mascotButton = new QPushButton(tr("Theme from the companion picture"), this);
    imageRow->addWidget(imageButton);
    imageRow->addWidget(mascotButton);
    left->addLayout(imageRow);

    auto* group = new QGroupBox(tr("Colors (click to change)"), this);
    auto* grid = new QGridLayout(group);
    grid->setVerticalSpacing(4);
    for(int role = 0; role < RoleCount; role++)
    {
        auto* label = new QLabel(roleLabel(role), group);
        mRoleButtons[role] = new QPushButton(group);
        mRoleButtons[role]->setCursor(Qt::PointingHandCursor);
        mRoleButtons[role]->setMinimumWidth(110);
        const int column = role < 9 ? 0 : 2;
        const int row = role < 9 ? role : role - 9;
        grid->addWidget(label, row, column);
        grid->addWidget(mRoleButtons[role], row, column + 1);
        connect(mRoleButtons[role], &QPushButton::clicked, this, [this, role]()
        {
            pickRole(role);
        });
    }
    left->addWidget(group);

    auto* nameRow = new QHBoxLayout();
    nameRow->addWidget(new QLabel(tr("Theme name:"), this));
    mName = new QLineEdit(this);
    mName->setPlaceholderText(tr("My Theme"));
    nameRow->addWidget(mName, 1);
    left->addLayout(nameRow);

    auto* buttons = new QHBoxLayout();
    auto* saveButton = new QPushButton(tr("Save && apply"), this);
    saveButton->setDefault(true);
    auto* closeButton = new QPushButton(tr("Close"), this);
    buttons->addStretch();
    buttons->addWidget(saveButton);
    buttons->addWidget(closeButton);
    left->addLayout(buttons);
    mStatus = new QLabel(tr("Pick a starting theme, change any color, and see the result on the right."), this);
    mStatus->setWordWrap(true);
    left->addWidget(mStatus);
    left->addStretch();

    root->addLayout(left, 0);
    mPreview = new ThemePreview(this);
    root->addWidget(mPreview, 1);

    connect(mPreset, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ThemeStudioDialog::presetChanged);
    connect(imageButton, &QPushButton::clicked, this, &ThemeStudioDialog::fromImage);
    connect(mascotButton, &QPushButton::clicked, this, &ThemeStudioDialog::fromMascot);
    connect(saveButton, &QPushButton::clicked, this, &ThemeStudioDialog::save);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::reject);
    mascotButton->setEnabled(!GuideTheme::loadMascot().isNull());

    // Start from the active theme when it is known
    char selected[MAX_SETTING_SIZE] = "";
    BridgeSettingGet("Theme", "Selected", selected);
    const int current = mPreset->findText(QString::fromUtf8(selected));
    mPreset->setCurrentIndex(current >= 0 ? current : 0);
    presetChanged(mPreset->currentIndex());
}

void ThemeStudioDialog::setPaletteValues(const Palette & palette)
{
    mPalette = palette;
    for(int role = 0; role < RoleCount; role++)
        paintSwatch(mRoleButtons[role], mPalette[role]);
    mPreview->setThemePalette(mPalette);
}

void ThemeStudioDialog::presetChanged(int index)
{
    if(index < 0 || index >= mPresets.size())
        return;
    setPaletteValues(mPresets[index].second);
    mName->setText(mPresets[index].first + QStringLiteral(" Custom"));
}

void ThemeStudioDialog::pickRole(int role)
{
    const QColor color = QColorDialog::getColor(mPalette[role], this, roleLabel(role));
    if(!color.isValid())
        return;
    mPalette[role] = color;
    setPaletteValues(mPalette);
}

void ThemeStudioDialog::applyPaletteFromImage(const QImage & image, const QString & suggestedName)
{
    if(image.isNull())
    {
        mStatus->setText(tr("Could not read that picture."));
        return;
    }
    setPaletteValues(ThemeEngine::fromImage(image));
    mName->setText(suggestedName);
    mStatus->setText(tr("Colors extracted from the picture. Adjust any color, then Save & apply."));
}

void ThemeStudioDialog::fromImage()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Choose a picture"), QString(), tr("Images (*.png *.jpg *.jpeg *.bmp *.webp *.gif)"));
    if(path.isEmpty())
        return;
    applyPaletteFromImage(QImage(path), QFileInfo(path).completeBaseName().left(32));
}

void ThemeStudioDialog::fromMascot()
{
    applyPaletteFromImage(GuideTheme::loadMascot().toImage(), QStringLiteral("Companion"));
}

void ThemeStudioDialog::save()
{
    const QString name = mName->text().trimmed();
    static const QRegularExpression invalid(QStringLiteral("[\\\\/:*?\"<>|]"));
    if(name.isEmpty() || name.contains(invalid) || name.startsWith(QChar('.')))
    {
        mStatus->setText(tr("Choose a name without \\ / : * ? \" < > |"));
        return;
    }
    if(name.compare(QStringLiteral("Dark"), Qt::CaseInsensitive) == 0 || name.compare(QStringLiteral("Default"), Qt::CaseInsensitive) == 0)
    {
        mStatus->setText(tr("\"Dark\" and \"Default\" are built-in themes; choose another name."));
        return;
    }
    if(QFileInfo::exists(themesDirectory() + QChar('/') + name) &&
            QMessageBox::question(this, tr("Replace theme"), tr("A theme named \"%1\" already exists. Replace it?").arg(name)) != QMessageBox::Yes)
        return;
    QString error;
    if(!generateTheme(name, mPalette, &error))
    {
        mStatus->setText(error);
        return;
    }
    mStatus->setText(tr("Saved to themes\\%1 and applied.").arg(name));
    emit themeSaved(name);
}

// ---------------------------------------------------------------------------
// Quick theme switcher (Ctrl+Shift+T)
// ---------------------------------------------------------------------------
namespace
{
    class SwatchDelegate : public QStyledItemDelegate
    {
    public:
        using QStyledItemDelegate::QStyledItemDelegate;

        QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override
        {
            return QSize(360, 46);
        }

        void paint(QPainter* painter, const QStyleOptionViewItem & option, const QModelIndex & index) const override
        {
            const QVector<QColor> swatch = index.data(Qt::UserRole).value<QVector<QColor>>();
            const QString name = index.data(Qt::DisplayRole).toString();
            const bool current = index.data(Qt::UserRole + 1).toBool();
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing);
            const QRectF card = QRectF(option.rect).adjusted(4, 3, -4, -3);
            const QColor background = swatch.value(0, QColor(30, 30, 30));
            const QColor text = swatch.value(1, QColor(230, 230, 230));
            QPainterPath path;
            path.addRoundedRect(card, 7, 7);
            painter->fillPath(path, background);
            const bool selected = option.state & QStyle::State_Selected;
            painter->setPen(QPen(selected ? swatch.value(2, QColor(120, 160, 255)) : QColor(128, 128, 128, 90), selected ? 2.5 : 1));
            painter->drawPath(path);
            QFont font = option.font;
            font.setPointSizeF(10.5);
            font.setBold(selected);
            painter->setFont(font);
            painter->setPen(text);
            painter->drawText(card.adjusted(14, 0, -150, 0), Qt::AlignVCenter | Qt::AlignLeft, name + (current ? QStringLiteral("  ✓") : QString()));
            double x = card.right() - 16;
            for(int i = swatch.size() - 1; i >= 2; i--)
            {
                painter->setPen(Qt::NoPen);
                painter->setBrush(swatch[i]);
                painter->drawEllipse(QPointF(x, card.center().y()), 7.5, 7.5);
                x -= 21;
            }
            painter->restore();
        }
    };
}

ThemeSwitcherDialog::ThemeSwitcherDialog(const QString & currentTheme, QWidget* parent)
    : QDialog(parent), mOriginal(currentTheme), mPreviewed(currentTheme)
{
    setWindowTitle(tr("Themes"));
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);
    resize(420, 560);
    auto* layout = new QVBoxLayout(this);
    mSearch = new QLineEdit(this);
    mSearch->setPlaceholderText(tr("Type to filter · ↑↓ preview · Enter keep · Esc cancel"));
    mSearch->installEventFilter(this);
    layout->addWidget(mSearch);
    mList = new QListWidget(this);
    mList->setItemDelegate(new SwatchDelegate(mList));
    mList->setSpacing(1);
    mList->setStyleSheet(QStringLiteral("QListWidget { border: none; background: transparent; }"));
    layout->addWidget(mList, 1);

    for(const QString & name : installedThemes())
    {
        auto* item = new QListWidgetItem(name, mList);
        item->setData(Qt::UserRole, QVariant::fromValue(themeSwatch(name)));
        item->setData(Qt::UserRole + 1, name == currentTheme);
        if(name == currentTheme)
            mList->setCurrentItem(item);
    }

    mDebounce = new QTimer(this);
    mDebounce->setSingleShot(true);
    mDebounce->setInterval(220);
    connect(mDebounce, &QTimer::timeout, this, [this]()
    {
        auto* item = mList->currentItem();
        if(!item || item->text() == mPreviewed)
            return;
        mPreviewed = item->text();
        emit previewTheme(mPreviewed);
    });
    connect(mList, &QListWidget::currentItemChanged, this, [this]()
    {
        mDebounce->start();
    });
    connect(mList, &QListWidget::itemActivated, this, [this]()
    {
        mDebounce->stop();
        auto* item = mList->currentItem();
        if(item && item->text() != mPreviewed)
            emit previewTheme(item->text());
        accept();
    });
    connect(mSearch, &QLineEdit::textChanged, this, &ThemeSwitcherDialog::filter);
    connect(mSearch, &QLineEdit::returnPressed, this, [this]()
    {
        mDebounce->stop();
        auto* item = mList->currentItem();
        if(item && item->text() != mPreviewed)
            emit previewTheme(item->text());
        accept();
    });
    mSearch->setFocus();
}

void ThemeSwitcherDialog::filter(const QString & text)
{
    QListWidgetItem* first = nullptr;
    for(int i = 0; i < mList->count(); i++)
    {
        auto* item = mList->item(i);
        const bool show = item->text().contains(text, Qt::CaseInsensitive);
        item->setHidden(!show);
        if(show && !first)
            first = item;
    }
    if(mList->currentItem() && mList->currentItem()->isHidden() && first)
        mList->setCurrentItem(first);
}

bool ThemeSwitcherDialog::eventFilter(QObject* watched, QEvent* event)
{
    if(watched == mSearch && event->type() == QEvent::KeyPress)
    {
        auto* key = static_cast<QKeyEvent*>(event);
        if(key->key() == Qt::Key_Down || key->key() == Qt::Key_Up)
        {
            const int step = key->key() == Qt::Key_Down ? 1 : -1;
            int row = mList->currentRow();
            for(int i = 0; i < mList->count(); i++)
            {
                row = (row + step + mList->count()) % mList->count();
                if(!mList->item(row)->isHidden())
                    break;
            }
            mList->setCurrentRow(row);
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}

void ThemeSwitcherDialog::reject()
{
    mDebounce->stop();
    if(mPreviewed != mOriginal)
        emit previewTheme(mOriginal);
    QDialog::reject();
}
