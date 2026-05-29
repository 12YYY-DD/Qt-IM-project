#ifndef FILE_H
#define FILE_H

#include "protocol.h"

#include <QFile>
#include <QListWidget>
#include <QWidget>

namespace Ui {
class File;
}

class File : public QWidget
{
    Q_OBJECT

public:
    explicit File(QWidget *parent = nullptr);
    ~File();
    QString m_strFileName;
    QString m_strUserPath;
    QString m_strCurPath;
    QString m_newName;
    QString m_strUploadFilePath;
    qint64 m_iUploadFileSize;
    QList<FileInfo*>m_pFileInfoList;
    void updateFileList(QList<FileInfo*> pFileList);
    void flushFile();
    void uploadFile();
    Ui::File *ui;
private:
    void onUploadError(const QString &err);

private slots:
    void on_mkDir_PB_clicked();

    void on_flush_PB_clicked();


    void on_delfile_PB_clicked();
    void on_rename_PB_clicked();
    void on_return__PB_clicked();
    void on_upload_PB_clicked();
    void on_listWidget_itemDoubleClicked(QListWidgetItem *item);
};

#endif // FILE_H
