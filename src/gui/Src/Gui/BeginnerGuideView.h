#pragma once

#include <QWidget>
#include "Bridge.h"

class QTextBrowser;
class QTabWidget;
class QToolButton;

class BeginnerGuideView : public QWidget
{
    Q_OBJECT

public:
    explicit BeginnerGuideView(QWidget* parent = nullptr);
    ~BeginnerGuideView() override;

public slots:
    void setAddress(duint va);
    void refresh();
    void debugStateChangedSlot(DBGSTATE state);
    void explainCurrentInstruction();
    void showBasics();
    void applyTheme();

private:
    QTextBrowser* mExplain;
    QTextBrowser* mBasics;
    QTabWidget* mTabs;
    QWidget* mMascot = nullptr;
    QToolButton* mMascotToggle = nullptr;
    bool mMascotEnabled = true;
    duint mAddress = 0;
    bool mBasicsReady = false;

    void updateMascotVisibility();

protected:
    void resizeEvent(QResizeEvent* event) override;

private:

    void updateExplanation();
    void setupUi();
    QString buildWelcomeHtml(const QString & notice = QString()) const;
    QString buildBasicsHtml();
};
