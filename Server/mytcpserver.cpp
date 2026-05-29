#include "mytcpserver.h"
#include "mytcpsocket.h"
#include "clienttask.h"

MyTcpServer &MyTcpServer::getInstance()//服务器单例模式
{
    static MyTcpServer instance;
    return instance;
}

void MyTcpServer::incomingConnection(qintptr handle)//用子类重写函数
{
    qDebug()<<"新客户端连接";
    MyTcpSocket* pTcpsocket = new MyTcpSocket;//创建一个MyTcpSocket对象通信，pTcpsocket是指向对象的指针
    pTcpsocket->setSocketDescriptor(handle);//使用pTcpsocket指针来指向handle可以收发数据
    m_tcpSocketList.append(pTcpsocket);//将所有被指向的客户端存放到表里，管理客户端连接

    // create a ClientTask and start it in the thread pool
    ClientTask* task = new ClientTask(pTcpsocket);
    m_threadPool.start(task);
    /*for(int i=0;i<m_tcpSocketList.size();i++)
    {
        qDebug()<<m_tcpSocketList[i];
    }*/
}

void MyTcpServer::removeSocket(MyTcpSocket *mysocket)
{
     if(mysocket==NULL)
     {
        return;
     }
     m_tcpSocketList.removeOne(mysocket);
     mysocket->deleteLater();
     mysocket=NULL;
     for(int i=0;i<m_tcpSocketList.size();i++)
     {
         qDebug()<<m_tcpSocketList[i]->m_strLoginName;
     }
}

void MyTcpServer::resend(char *tarName, PDU *pdu)//转发函数
{
    if(tarName==NULL||pdu==NULL)
    {
        return;
    }
    for(int i=0;i<m_tcpSocketList.size();i++)
    {
        if(tarName==m_tcpSocketList[i]->m_strLoginName)
        {
            m_tcpSocketList[i]->write((char*)pdu,pdu->uiTotalLen);
            qDebug()<<"resend msg pdu->uiTotalLen"<<pdu->uiTotalLen
                  <<"pdu->uiMsgLen"<<pdu->uiMsgLen
                  <<"pdu->uiType"<<pdu->uiType
                  <<"pdu->caData"<<pdu->caData
                  <<"pdu->caData"<<pdu->caData+32
                   <<"pdu->caMsg"<<pdu->caMsg;
        }
    }
}

MyTcpServer::MyTcpServer()
{

}
