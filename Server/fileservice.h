#pragma once

#include "protocol.h"
#include <QCryptographicHash>
#include <QFile>
#include <QTemporaryFile>
#include <memory>

class MyTcpSocket;

class FileService
{
public:
    explicit FileService(MyTcpSocket &connection);
    void handle(const PDU *packet);
    static bool validName(const QString &name);
    static bool ensureHome(const QString &account);
    static bool initialize();
private:
    void list(const QString &directory);
    void change(unsigned type, const QJsonObject &request);
    void uploadStart(const QJsonObject &request);
    void uploadData(const PDU *packet);
    void uploadFinish(const QJsonObject &request);
    void downloadStart(const QJsonObject &request);
    void downloadNext();
    void share(const QJsonObject &request);
    void error(unsigned operation, const QString &reason, const QString &token = {});
    QString resolve(const QString &relative, bool allowNew = false) const;

    MyTcpSocket &socket;
    std::unique_ptr<QTemporaryFile> upload;
    QString uploadTarget;
    qint64 uploadSize = 0;
    qint64 uploaded = 0;
    QCryptographicHash uploadHash{QCryptographicHash::Sha256};
    QFile download;
    qint64 downloadSize = 0;
    qint64 downloaded = 0;
    QCryptographicHash downloadHash{QCryptographicHash::Sha256};
};
