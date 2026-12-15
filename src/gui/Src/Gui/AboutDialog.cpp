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
                              "<span style=\"color:#5a6478;\">Debugger &amp; malware analysis edition by "
                              "<b style=\"color:#7c4dff;\">S4udiRoot</b></span><br>"
                              "<span style=\"color:#5a6478;\">with <b style=\"color:#00d4ff;\">S4udiHacker</b></span><br><br>"
                              "Beginner Guide &middot; Malware Analyzer &middot; Behavior &amp; Anti-Analysis &middot; English / Arabic &middot; 17 themes<br><br>"
                              "<span style=\"color:#5a6478;\">Based on x64dbg &mdash; an open-source x64/x32 debugger for Windows "
                              "by the x64dbg contributors (GPLv3).</span>"));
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
