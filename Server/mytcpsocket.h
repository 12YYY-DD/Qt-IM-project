#ifndef MYTCPSOCKET_H
#define MYTCPSOCKET_H

#include "msghandler.h"
#include "fileservice.h"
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
    FileService files;
    QByteArray buffer;
    void sendMsg(PDU* pdu);//响应
    PDU* handleMsg(PDU* pdu);
public slots:
    void recvMsg();
    void ClientOffLine();
};

#endif // MYTCPSOCKET_H
