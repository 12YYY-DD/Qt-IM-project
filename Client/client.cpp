#include "client.h"
#include "index.h"
#include "protocol.h"
#include "ui_client.h"
#include<QFile>
#include<QDebug>
#include <QMessageBox>
#include <QHostAddress>


Client::Client(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::Client)
{
    ui->setupUi(this);
    loadconfig();//加载配置
    socket.connectToHost(QHostAddress(m_strIP),m_usPort);//客户端的socket主动连接服务器的端口和IP
    connect(&socket,&QTcpSocket::connected,this,&Client::showConnect);//使用信号槽
    connect(&socket,&QTcpSocket::readyRead,this,&Client::recvMsg);
    m_prh=new ResHandler;
}

Client::~Client()
{
    delete ui;
    delete m_prh;
}

void Client::loadconfig()//加载进程
{
    QFile file(":/connect.config");//路径打开文件冒号开头
    if (file.open(QIODevice::ReadOnly))//只读
    {
        QByteArray data=file.readAll();//读取文件
        //QString strdata= QString::fromUtf8(data);
        QString strdata(data);//将数据转换成字符串
        QStringList DataList = strdata.split("\r\n");//用分隔函数分开表中数据
        m_strIP=DataList[0];
        m_usPort=DataList[1].toUShort();
        m_strRootPath=DataList[2];
        qDebug()<<"IP:"<<m_strIP<<"Port:"<<m_usPort<<"strRootPath"<<m_strRootPath;
        file.close();
    }
    else
    {
        QMessageBox::information(this, "提示","打开文件失败");
        qDebug()<<"connect.config打开失败";
    }
}

PDU *Client::readMsg()
{
    qDebug()<<"readMsg接受消息长度"<<socket.bytesAvailable();
    uint uiPDULen=0;
    socket.read((char*)&uiPDULen,sizeof(uint));//读取pdu总长度

    uint uiMsgLen=uiPDULen-sizeof(PDU);
    PDU* pdu =mkPDU(uiMsgLen);
    socket.read((char*)pdu+sizeof(uint),uiPDULen-sizeof(uint));
    qDebug()<<"send msg pdu->uiTotalLen"<<pdu->uiTotalLen
          <<"pdu->uiMsgLen"<<pdu->uiMsgLen
          <<"pdu->uiType"<<pdu->uiType
          <<"pdu->caData"<<pdu->caData
          <<"pdu->caData"<<pdu->caData+32
           <<"pdu->caMsg"<<pdu->caMsg;
    return pdu;
}

void Client::handleMsg(PDU *pdu)
{
    m_prh->pdu=pdu;
    qDebug()<<"send handle pdu->uiTotalLen"<<pdu->uiTotalLen
          <<"pdu->uiMsgLen"<<pdu->uiMsgLen
          <<"pdu->uiType"<<pdu->uiType
          <<"pdu->caData"<<pdu->caData
          <<"pdu->caData"<<pdu->caData+32
           <<"pdu->caMsg"<<pdu->caMsg;
    switch(pdu->uiType)
    {
        case ENUM_MSG_TYPE_REGIST_RESPOND:
        {
            m_prh->regist();
            break;
        }
        case ENUM_MSG_TYPE_LOGIN_RESPOND:
        {
            m_prh->login();
            break;
        }
        case ENUM_MSG_TYPE_FIND_RESPOND:
        {
            m_prh->finduser();
            break;
        }
        case ENUM_MSG_TYPE_ONLINEUSER_RESPOND:
        {
            m_prh->onlineuser();
            break;
        }
        case ENUM_MSG_TYPE_FLUSHFRIEND_RESPOND:
        {
            m_prh->flushfriend();
            break;
        }
        case ENUM_MSG_TYPE_ADDFRIEND_RESPOND:
        {
            m_prh->addfriend();
            break;
        }
        case ENUM_MSG_TYPE_DELFRIEND_RESPOND:
        {
            m_prh->delfriend();
            break;
        }
        case ENUM_MSG_TYPE_CHAT_REQUEST:
        {
            m_prh->chat();
            break;
        }
        case ENUM_MSG_TYPE_ADDFRIEND_REQUEST:
        {
            m_prh->addfriendresend();
            break;
        }
        case ENUM_MSG_TYPE_ADDFRIENDAGREE_RESPOND:
        {
            m_prh->addfriendagree();
            break;
        }
        case ENUM_MSG_TYPE_CREATEFILE_RESPOND:
        {
            m_prh->createmkdir();
            break;
        }
        case ENUM_MSG_TYPE_DELFILE_RESPOND:
        {
            m_prh->delfile();
            break;
        }
        case ENUM_MSG_TYPE_FLUSHFILE_RESPOND:
        {
            m_prh->flushfile();
            break;
        }
        case ENUM_MSG_TYPE_RENAME_RESPOND:
        {
            m_prh->rename();
            break;
        }
        case ENUM_MSG_TYPE_UPLOADFILE_INIT_RESPOND:
        {
            m_prh->uploadfileinit();
            break;
        }
        case ENUM_MSG_TYPE_UPLOADFILE_FINISH_RESPOND:
        {
            m_prh->uploadfilefinish();
            break;
        }
        default:
        break;
    }

}
Client &Client::getinstance()//提供的创建对象模式
{
   static Client instance;//创建静态局部变量作为创建对象的方法
   return instance;
}

void Client::sendMsg(PDU *pdu)
{
    socket.write((char*)pdu,pdu->uiTotalLen);
    qDebug()<<"send msg pdu->uiTotalLen"<<pdu->uiTotalLen
          <<"pdu->uiMsgLen"<<pdu->uiMsgLen
          <<"pdu->uiType"<<pdu->uiType
          <<"pdu->caData"<<pdu->caData
          <<"pdu->caData"<<pdu->caData+32
           <<"pdu->caMsg"<<pdu->caMsg;
    free(pdu);
    pdu=NULL;
}

void Client::showConnect()//提示是否连接
{
    qDebug()<<"服务器连接成功";
}




void Client::recvMsg()
{
    qDebug()<<"recvMsg接受消息长度"<<socket.bytesAvailable();
    QByteArray data = socket.readAll();
    buffer.append(data);
    while(buffer.size()>=int(sizeof (PDU)))
    {
        PDU* pdu=(PDU*)buffer.data();
        if(buffer.size()<int(pdu->uiTotalLen))
        {
            break;
        }

        handleMsg(pdu);
        buffer.remove(0,pdu->uiTotalLen);
    }
}

void Client::on_regist_PB_clicked()
{
    QString strName=ui->name_LE->text();
    QString strPwd=ui->pwd_LE->text();
    if(strName.isEmpty()||strPwd.isEmpty()||strName.toStdString().size()>32||strPwd.toStdString().size()>32)
    {
        QMessageBox::information(this,"提示","用户名或密码长度非法");
        return;
    }
    PDU* pdu=mkPDU();
    memcpy(pdu->caData,strName.toStdString().c_str(),32);
    memcpy(pdu->caData+32,strPwd.toStdString().c_str(),32);
    pdu->uiType=ENUM_MSG_TYPE_REGIST_REQUEST;
    sendMsg(pdu);
}

void Client::on_login_PB_clicked()
{
    QString strName=ui->name_LE->text();
    QString strPwd=ui->pwd_LE->text();
    if(strName.isEmpty()||strPwd.isEmpty()||strName.toStdString().size()>32||strPwd.toStdString().size()>32)
    {
        QMessageBox::information(this,"提示","用户名或密码长度非法");
        return;
    }
    PDU* pdu=mkPDU();
    memcpy(pdu->caData,strName.toStdString().c_str(),32);
    m_strLoginName =strName;
    memcpy(pdu->caData+32,strPwd.toStdString().c_str(),32);
    pdu->uiType=ENUM_MSG_TYPE_LOGIN_REQUEST;
    sendMsg(pdu);
}

