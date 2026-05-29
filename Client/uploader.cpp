#include "uploader.h"
#include <QFile>
#include <QThread>
#include <QFileInfo>
#include <QDebug>

Uploader::Uploader(const QString &filePath, const QString &remoteDir, QObject *parent)
    : QObject(parent), m_filePath(filePath), m_remoteDir(remoteDir)
{
}

Uploader::~Uploader()
{
}

void Uploader::start()
{
    QThread *thread = new QThread;
    this->moveToThread(thread);
    connect(thread, &QThread::started, this, &Uploader::doUpload);
    connect(this, &Uploader::uploadFinished, thread, &QThread::quit);
    connect(thread, &QThread::finished, thread, &QThread::deleteLater);
    connect(this, &Uploader::uploadFinished, this, &Uploader::deleteLater);
    connect(this, &Uploader::uploadError, this, &Uploader::deleteLater);
    thread->start();
}

void Uploader::doUpload()
{
    QFileInfo fi(m_filePath);
    if(!fi.exists())
    {
        emit uploadError("文件不存在");
        emit uploadFinished();
        return;
    }

    QFile file(m_filePath);
    if(!file.open(QIODevice::ReadOnly))
    {
        emit uploadError("无法打开文件");
        emit uploadFinished();
        return;
    }

    while(!file.atEnd())
    {
        QByteArray data = file.read(4096);
        if(data.isEmpty() && !file.atEnd())
        {
            // read error
            emit uploadError("读取文件出错");
            file.close();
            emit uploadFinished();
            return;
        }
        PDU* pdu = mkPDU(data.size());
        pdu->uiType = ENUM_MSG_TYPE_UPLOADFILE_CONTENT_REQUEST;
        if(data.size() > 0)
        {
            memcpy(pdu->caMsg, data.constData(), data.size());
        }
        emit sendPdu(pdu);
    }

    // all content sent
    file.close();
    emit uploadFinished();
}
