#include "mytcpserver.h"

#include "server.h"

#include <QFile>
#include <QDir>
#include<QDebug>
#include <QMessageBox>
Server::Server(QWidget *parent)
    : QWidget(parent)
{
    loadconfig();
    MyTcpServer::getInstance().listen(QHostAddress(m_strIP),m_usPort);//监听信号创建对象

}

Server::~Server()
{
}

void Server::loadconfig()
{
    QFile file(":/connect.config");
    if (file.open(QIODevice::ReadOnly))
    {
        QByteArray data=file.readAll();
        //QString strdata= QString::fromUtf8(data);
        QString strdata(data);
        QStringList DataList = strdata.split("\r\n");
        m_strIP=DataList[0];
        m_usPort=DataList[1].toUShort();
        m_strRootPath=DataList[2];
        QDir dir;
        if(!dir.exists(m_strRootPath))
        {
            dir.mkpath(m_strRootPath);
        }
        qDebug()<<"IP:"<<m_strIP<<Qt::endl<<"Port:"<<m_usPort<<"strRootPath"<<m_strRootPath;
        file.close();
    }
    else
    {
        QMessageBox::information(this, "提示","打开文件失败");
        qDebug()<<"connect.config打开失败";
    }
}

Server &Server::getinstance()
{
    static Server instance;
    return instance;
}

