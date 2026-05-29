#ifndef MYTCPSOCKET_H
#define MYTCPSOCKET_H

#include "msghandler.h"
#include "protocol.h"

#include <QFile>
#include <QObject>
#include <QTcpSocket>

class MyTcpSocket : public QTcpSocket
{
    Q_OBJECT
public:
    MyTcpSocket();
    ~MyTcpSocket();
    QString m_strLoginName;//登录名
    Msghandler* m_pmh;//用来调用Msghandler类的成员
    QFile m_uploadFile;
    qint64 m_iUploadTotalSize;
    qint64 m_iUploadReceivedSize;
    bool m_bUploadInProgress;
    QByteArray buffer;
    void sendMsg(PDU* pdu);//响应
    PDU* readMsg();//读取
    PDU* handleMsg(PDU* pdu);
    PDU* handleUploadInit(PDU* pdu);
    PDU* handleUploadContent(PDU* pdu);
public slots:
    void recvMsg();
    void ClientOffLine();
};

#endif // MYTCPSOCKET_H
