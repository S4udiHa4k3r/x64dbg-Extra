#pragma once

// Theme Studio, theme-from-image and the quick theme switcher (x64dbg Extra, S4udiRoot).
// Themes are generated from the built-in Dark theme exactly like tools/generate-themes.py:
// every Dark color is mapped to a semantic palette role.

#include <QColor>
#include <QDialog>
#include <QImage>
#include <QMap>
#include <QStringList>
#include <QVector>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QTimer;

namespace ThemeEngine
{
    enum Role
    {
        Bg0, Bg, Bg1, Bg2, Bg3, Border, Dim, Fg, Bright,
        Blue, Purple, Pink, Orange, Green, Yellow, Red,
        RoleCount
    };

    struct Palette
    {
        QColor colors[RoleCount];
        QColor & operator[](int role)
        {
            return colors[role];
        }
        const QColor & operator[](int role) const
        {
            return colors[role];
        }
    };

    QString roleKey(int role);    // "bg0", "blue", ...
    QString roleLabel(int role);  // human readable (Arabic + English)
    QVector<QPair<QString, Palette>> presets();
    Palette fromImage(const QImage & image);
    // Color the Dark theme uses for a style.ini key, recolored for the palette.
    QColor mappedColor(const Palette & palette, const QString & key);
    bool generateTheme(const QString & name, const Palette & palette, QString* error);
    bool loadSavedPalette(const QString & name, Palette & palette);
    QString themesDirectory();
    QStringList installedThemes(); // includes "Default"
    // Preview colors of an installed theme: background, text, mnemonic, call, register, value, cip
    QVector<QColor> themeSwatch(const QString & name);
}

class ThemePreview : public QWidget
{
public:
    explicit ThemePreview(QWidget* parent = nullptr);
    void setThemePalette(const ThemeEngine::Palette & palette);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    ThemeEngine::Palette mPalette;
};

class ThemeStudioDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ThemeStudioDialog(QWidget* parent = nullptr);

signals:
    void themeSaved(const QString & name);

private slots:
    void presetChanged(int index);
    void pickRole(int role);
    void fromImage();
    void fromMascot();
    void save();

private:
    void setPaletteValues(const ThemeEngine::Palette & palette);
    void applyPaletteFromImage(const QImage & image, const QString & suggestedName);

    ThemeEngine::Palette mPalette;
    QVector<QPair<QString, ThemeEngine::Palette>> mPresets;
    QComboBox* mPreset = nullptr;
    QLineEdit* mName = nullptr;
    QPushButton* mRoleButtons[ThemeEngine::RoleCount] = {};
    ThemePreview* mPreview = nullptr;
    QLabel* mStatus = nullptr;
};

class ThemeSwitcherDialog :
    public QDialog
{
    Q_OBJECT

public:
    explicit ThemeSwitcherDialog(const QString & currentTheme, QWidget* parent = nullptr);

signals:
    void previewTheme(const QString & name);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void reject() override;

private:
    void filter(const QString & text);

    QString mOriginal;
    QString mPreviewed;
    QLineEdit* mSearch = nullptr;
    QListWidget* mList = nullptr;
    QTimer* mDebounce = nullptr;
};
