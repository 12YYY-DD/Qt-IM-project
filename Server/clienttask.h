#ifndef CLIENTTASK_H
#define CLIENTTASK_H

#include <QObject>
#include <QRunnable>
#include "mytcpsocket.h"

class ClientTask : public QObject, public QRunnable
{
    Q_OBJECT
public:
    explicit ClientTask(MyTcpSocket *socket, QObject *parent = nullptr);
    ~ClientTask();

    void run() override;

private:
    MyTcpSocket *m_socket;
};

#endif // CLIENTTASK_H
