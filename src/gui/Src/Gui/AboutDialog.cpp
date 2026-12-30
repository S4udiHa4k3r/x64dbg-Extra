#include "AboutDialog.h"
#include "UpdateChecker.h"
#include "ui_AboutDialog.h"
#include <StringUtil.h>
#include <QDesktopServices>
#include <QUrl>

AboutDialog::AboutDialog(UpdateChecker* updateChecker, QWidget* parent) :
    mUpdateChecker(updateChecker),
    QDialog(parent),
    ui(new Ui::AboutDialog)
{
    ui->setupUi(this);
    //set window flags
    setModal(true);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint | Qt::MSWindowsFixedSizeDialogHint);

    ui->lblVersion->setText(ToDateString(GetCompileDate()) + ", " __TIME__);
    ui->lblQrImage->installEventFilter(this);
    setWindowTitle(tr("About x64dbg Extra"));
    ui->lblAbout->setTextFormat(Qt::RichText);
    ui->lblAbout->setText(QStringLiteral(
                              "<span style=\"font-size:16pt; font-weight:bold; color:#7c4dff;\">x64dbg</span>"
                              "<span style=\"font-size:16pt; font-weight:bold; color:#00d4ff;\"> Extra</span><br>"
                              "Beginner Guide &middot; Malware Analyzer &middot; Behavior &amp; Anti-Analysis &middot; English / Arabic &middot; 17 themes<br><br>"
                              "<b>All Extra modifications and fixes by:</b><br>"
                              "<a href=\"https://www.1337te4m.online\">www.1337te4m.online</a><br>"
                              "Powered by: <b style=\"color:#ff5555;\">INSPECT TEAM</b><br>"
                              "Modded by: <b style=\"color:#7c4dff;\">S4udiRoot</b>, <b style=\"color:#00d4ff;\">S4udiHa4k3r</b><br><br>"
                              "Based on <a href=\"https://x64dbg.com\">x64dbg</a>, copyright &copy; the x64dbg contributors.<br>"
                              "Free software under the GNU GPL v3, without any warranty. See LICENSE.txt."));
    ui->lblAbout->setTextInteractionFlags(Qt::TextBrowserInteraction);
    ui->lblAbout->setOpenExternalLinks(true);
}

AboutDialog::~AboutDialog()
{
    delete ui;
}

bool AboutDialog::eventFilter(QObject* obj, QEvent* event)
{
    if(obj == ui->lblQrImage && event->type() == QEvent::MouseButtonPress)
        QDesktopServices::openUrl(QUrl("https://blockchain.info/address/1GuXgtCrLk4aYgivAT7xAi8zVHWk5CkEoY"));
    return false;
}

void AboutDialog::on_btnCheckUpdates_clicked()
{
    mUpdateChecker->checkForUpdates();
}
