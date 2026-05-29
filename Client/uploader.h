#ifndef UPLOADER_H
#define UPLOADER_H

#include <QObject>
#include "protocol.h"

class Uploader : public QObject
{
    Q_OBJECT
public:
    explicit Uploader(const QString &filePath, const QString &remoteDir, QObject *parent = nullptr);
    ~Uploader();

    void start();

signals:
    void sendPdu(PDU* pdu);
    void uploadError(const QString &err);
    void uploadFinished();

public slots:
    void doUpload();

private:
    QString m_filePath;
    QString m_remoteDir;
};

#endif // UPLOADER_H
