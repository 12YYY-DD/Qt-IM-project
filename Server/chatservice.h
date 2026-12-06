#pragma once
#include "protocol.h"
#include <QString>
#include <QJsonObject>
class MyTcpSocket;

namespace ChatService {
bool initialize();
void handle(MyTcpSocket &socket, const PDU *packet);
QJsonObject sharedMessage(MyTcpSocket &socket, const QString &token);
QJsonObject saveShare(MyTcpSocket &socket, const QString &peer, const QString &token,
                      const QString &snapshot, const QString &name, qint64 size);
void deliver(MyTcpSocket &socket, const QJsonObject &message);
void archive(const QString &account);
}
