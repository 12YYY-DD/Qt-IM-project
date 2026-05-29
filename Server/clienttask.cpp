#include "clienttask.h"
#include <QDebug>

ClientTask::ClientTask(MyTcpSocket *socket, QObject *parent)
    : QObject(parent), m_socket(socket)
{
    setAutoDelete(true);
}

ClientTask::~ClientTask()
{
}

void ClientTask::run()
{
    if(m_socket==nullptr)
    {
        return;
    }

    // move the two connect calls here so they are executed when the task runs
    // connect readyRead to recvMsg and disconnected to ClientOffLine
    QObject::connect(m_socket, &QTcpSocket::readyRead, m_socket, &MyTcpSocket::recvMsg);
    QObject::connect(m_socket, &QTcpSocket::disconnected, m_socket, &MyTcpSocket::ClientOffLine);

    qDebug() << "ClientTask running for socket:" << m_socket;
    // nothing else to do here; the socket will emit signals handled by MyTcpSocket
}
