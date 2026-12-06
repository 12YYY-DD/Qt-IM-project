#pragma once

#include <QTcpServer>
#include <QList>
#include "mytcpsocket.h"

class MyTcpServer : public QTcpServer
{
    Q_OBJECT
public:
    static MyTcpServer &getInstance();
    void incomingConnection(qintptr handle) override;
    void removeSocket(MyTcpSocket *socket);
    bool isOnline(const QString &account) const;
    QStringList onlineAccounts() const;
    void resend(const QString &account, PDU *packet);
    void pushFriends(const QString &account);
private:
    QList<MyTcpSocket *> sockets;
};
