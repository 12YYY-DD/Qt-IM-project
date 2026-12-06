#include "mytcpserver.h"
#include "operatedb.h"
#include "../friendwire.h"

MyTcpServer &MyTcpServer::getInstance()
{
    static MyTcpServer instance;
    return instance;
}

void MyTcpServer::incomingConnection(qintptr handle)
{
    auto *socket = new MyTcpSocket;
    socket->setParent(this);
    if (!socket->setSocketDescriptor(handle)) {
        socket->deleteLater();
        return;
    }
    sockets.append(socket);
    connect(socket, &QTcpSocket::readyRead, socket, &MyTcpSocket::recvMsg);
    connect(socket, &QTcpSocket::disconnected, socket, &MyTcpSocket::ClientOffLine);
}

void MyTcpServer::removeSocket(MyTcpSocket *socket)
{
    sockets.removeOne(socket);
    socket->deleteLater();
}

bool MyTcpServer::isOnline(const QString &account) const
{
    return onlineAccounts().contains(account);
}

QStringList MyTcpServer::onlineAccounts() const
{
    QStringList names;
    for (const auto *socket : sockets) {
        if (!socket->m_strLoginName.isEmpty() && socket->state() == QAbstractSocket::ConnectedState)
            names.append(socket->m_strLoginName);
    }
    return names;
}

void MyTcpServer::resend(const QString &account, PDU *packet)
{
    for (auto *socket : sockets) {
        if (socket->m_strLoginName == account && socket->state() == QAbstractSocket::ConnectedState)
            socket->write(reinterpret_cast<char *>(packet), packet->uiTotalLen);
    }
    free(packet);
}

void MyTcpServer::pushFriends(const QString &account)
{
    if (!isOnline(account))
        return;
    const auto state = operateDB::getInstance().friendState(account);
    if (!state.isEmpty())
        resend(account, FriendWire::packet(FriendWire::State, state));
    else
        resend(account, FriendWire::packet(FriendWire::Result, {{"operation",int(FriendWire::List)},{"error","好友列表读取失败，将重新连接"}}));
}
