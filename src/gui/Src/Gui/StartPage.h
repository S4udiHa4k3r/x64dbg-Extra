#pragma once

// Start page shown over the CPU tab while nothing is being debugged (x64dbg Extra, S4udiRoot).

#include <functional>

#include <QStringList>
#include <QWidget>

#include "Bridge.h"

class QLabel;
class QPushButton;
class QVBoxLayout;
class QFrame;

class ExtraStartPage : public QWidget
{
    Q_OBJECT

public:
    ExtraStartPage(QWidget* host, std::function<QStringList()> recentFiles);

    bool pageEnabled() const;

public slots:
    void setPageEnabled(bool enabled);
    void debugStateChanged(DBGSTATE state);
    void refresh();

signals:
    void openFileRequested();
    void attachRequested();
    void openPathRequested(const QString & path);
    void reconPathRequested(const QString & path);
    void guideRequested();
    void basicsRequested();
    void analyzerRequested();
    void themeStudioRequested();
    void themeSwitcherRequested();
    void enabledChanged(bool enabled);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    void applyTheme();
    void updateVisibility();
    void rebuildRecent();
    void setDropped(const QString & path);

    QWidget* mHost;
    std::function<QStringList()> mRecentFiles;
    bool mEnabled = true;
    bool mDebugging = false;
    bool mDismissed = false;
    bool mDragging = false;
    QString mDroppedPath;

    QFrame* mDropZone = nullptr;
    QLabel* mDropText = nullptr;
    QPushButton* mDropDebug = nullptr;
    QPushButton* mDropRecon = nullptr;
    QVBoxLayout* mRecentLayout = nullptr;
    QWidget* mRecentBox = nullptr;
};
