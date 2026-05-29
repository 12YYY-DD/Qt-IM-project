#ifndef MYTCPSERVER_H
#define MYTCPSERVER_H

#include "mytcpsocket.h"

#include <QObject>
#include <QTcpServer>

#include <QList>
#include <QThreadPool>
class MyTcpServer : public QTcpServer
{
    Q_OBJECT
public:
   static MyTcpServer& getInstance();
   void incomingConnection(qintptr handle) override;//每次连接自动调用
   void removeSocket(MyTcpSocket *mysocket);
   void resend(char* tarName,PDU*pdu);
private://单例模式
    MyTcpServer();
    MyTcpServer(const MyTcpServer& instance)=delete;
    MyTcpServer& operator=(const MyTcpServer&)=delete;
    QList<MyTcpSocket*> m_tcpSocketList;//创建一个存储
    QThreadPool m_threadPool;
};

#endif // MYTCPSERVER_H
