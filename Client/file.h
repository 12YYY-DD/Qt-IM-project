#ifndef FILE_H
#define FILE_H

#include "protocol.h"
#include <QCryptographicHash>
#include <QFile>
#include <QJsonObject>
#include <QSaveFile>
#include <QWidget>
#include <memory>

class QListWidgetItem;
class QProgressDialog;
namespace Ui { class File; }

class File : public QWidget
{
    Q_OBJECT
public:
    explicit File(QWidget *parent = nullptr);
    ~File();
    void flushFile();
    void downloadShared(const QString &id, const QString &name);
    void handlePacket(const PDU *packet);
    void disconnected();

private slots:
    void on_mkDir_PB_clicked();
    void on_flush_PB_clicked();
    void on_delfile_PB_clicked();
    void on_rename_PB_clicked();
    void on_return__PB_clicked();
    void on_upload_PB_clicked();
    void on_download_PB_clicked();
    void on_share_PB_clicked();
    void on_listWidget_itemDoubleClicked(QListWidgetItem *item);

private:
    enum class Transfer { Idle, Upload, Download, Cancelling };
    QString itemPath(const QString &name) const;
    void requestDirectory(const QString &path);
    void startUpload(const QString &source, const QString &directory, const QString &name);
    void startDownload(const QJsonObject &request, const QString &name);
    void sendUploadBlock();
    void showProgress(const QString &label);
    void reset();
    void cancel();
    void notice(const QString &message, bool ok = false);

    Ui::File *ui;
    QString currentDirectory;
    QString requestedDirectory;
    QString uploadDirectory;
    QFile source;
    std::unique_ptr<QSaveFile> destination;
    QProgressDialog *progress;
    Transfer transfer = Transfer::Idle;
    qint64 expected = 0;
    qint64 processed = 0;
    QCryptographicHash hash{QCryptographicHash::Sha256};
};

#endif
