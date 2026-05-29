#include "mytcpsocket.h"
#include "protocol.h"
#include "operatedb.h"
#include "mytcpserver.h"
#include <QFileInfo>

MyTcpSocket::MyTcpSocket()
{
    m_pmh=new Msghandler;
    m_iUploadTotalSize = 0;
    m_iUploadReceivedSize = 0;
    m_bUploadInProgress = false;
}

MyTcpSocket::~MyTcpSocket()
{
    if(m_uploadFile.isOpen())
    {
        m_uploadFile.close();
    }
    delete m_pmh;
}

void MyTcpSocket::sendMsg(PDU *pdu)
{
    if(pdu==NULL)
    {
        return;
    }
    this->write((char*)pdu,pdu->uiTotalLen);
    qDebug()<<"send msg pdu->uiTotalLen"<<pdu->uiTotalLen
          <<"pdu->uiMsgLen"<<pdu->uiMsgLen
          <<"pdu->uiType"<<pdu->uiType
          <<"pdu->caData"<<pdu->caData
          <<"pdu->caData"<<pdu->caData+32
          <<"pdu->caMsg"<<pdu->caMsg;
    free(pdu);
    pdu=NULL;
}

PDU *MyTcpSocket::readMsg()
{
    qDebug()<<"readMsg接受消息长度"<<this->bytesAvailable();

    uint uiPDULen=0;
    this->read((char*)&uiPDULen,sizeof(uint));//读取pdu总长度

    uint uiMsgLen=uiPDULen-sizeof(PDU);
    PDU* pdu =mkPDU(uiMsgLen);
    this->read((char*)pdu+sizeof(uint),uiPDULen-sizeof(uint));
    qDebug()<<"send msg pdu->uiTotalLen"<<pdu->uiTotalLen
          <<"pdu->uiMsgLen"<<pdu->uiMsgLen
          <<"pdu->uiType"<<pdu->uiType
          <<"pdu->caData"<<pdu->caData
          <<"pdu->caData"<<pdu->caData+32
           <<"pdu->caMsg"<<pdu->caMsg;
    return pdu;
}

PDU *MyTcpSocket::handleMsg(PDU *pdu)
{

    PDU *respdu=NULL;
    m_pmh->pdu=pdu;
    qDebug()<<"send handle pdu->uiTotalLen"<<pdu->uiTotalLen
          <<"pdu->uiMsgLen"<<pdu->uiMsgLen
          <<"pdu->uiType"<<pdu->uiType
          <<"pdu->caData"<<pdu->caData
          <<"pdu->caData"<<pdu->caData+32
           <<"pdu->caMsg"<<pdu->caMsg;
    switch (pdu->uiType)
    {
        case ENUM_MSG_TYPE_REGIST_REQUEST:
        {
            respdu= m_pmh->regist();
            break;
        }
        case ENUM_MSG_TYPE_LOGIN_REQUEST:
        {
            respdu= m_pmh->login(m_strLoginName);
            break;
        }
        case ENUM_MSG_TYPE_FIND_REQUEST:
        {
            respdu= m_pmh->finduser();
            break;
        }
        case ENUM_MSG_TYPE_ONLINEUSER_REQUEST:
        {
            respdu= m_pmh->onlineuser();
            break;
        }
        case ENUM_MSG_TYPE_FLUSHFRIEND_REQUEST:
        {
            respdu= m_pmh->flushfriend();
            break;
        }
        case ENUM_MSG_TYPE_ADDFRIEND_REQUEST:
        {
            respdu= m_pmh->addfriend();
            break;
        }
        case ENUM_MSG_TYPE_DELFRIEND_REQUEST:
        {
            respdu= m_pmh->delfriend();
            break;
        }
        case ENUM_MSG_TYPE_CHAT_REQUEST:
        {
            respdu= m_pmh->chat();
            break;
        }
        case ENUM_MSG_TYPE_ADDFRIENDAGREE_REQUEST:
        {
            respdu= m_pmh->addfriendagree();
            break;
        }
        case ENUM_MSG_TYPE_CREATEFILE_REQUEST:
        {
            respdu= m_pmh->createfile();
            break;
        }
        case ENUM_MSG_TYPE_FLUSHFILE_REQUEST:
        {
            respdu= m_pmh->flushfile();
            break;
        }
        case ENUM_MSG_TYPE_DELFILE_REQUEST:
        {
            respdu= m_pmh->delfile();
            break;
        }
        case ENUM_MSG_TYPE_RENAME_REQUEST:
        {
            respdu= m_pmh->rename();
            break;
        }
        case ENUM_MSG_TYPE_UPLOADFILE_INIT_REQUEST:
        {
            respdu = handleUploadInit(pdu);
            break;
        }
        case ENUM_MSG_TYPE_UPLOADFILE_CONTENT_REQUEST:
        {
            respdu = handleUploadContent(pdu);
            break;
        }
        default:
        break;
    }


    return respdu;
}

PDU *MyTcpSocket::handleUploadInit(PDU *pdu)
{
    char caFileName[32] = {'\0'};
    qint64 iFileSize = 0;
    memcpy(caFileName, pdu->caData, 32);
    memcpy(&iFileSize, pdu->caData + 32, sizeof(qint64));

    QString strDirPath = pdu->caMsg;
    QString strFilePath = QString("%1/%2").arg(strDirPath).arg(caFileName);

    if(m_uploadFile.isOpen())
    {
        m_uploadFile.close();
    }

    m_uploadFile.setFileName(strFilePath);
    bool ret = m_uploadFile.open(QIODevice::WriteOnly | QIODevice::Truncate);
    if(ret)
    {
        m_iUploadTotalSize = iFileSize;
        m_iUploadReceivedSize = 0;
        m_bUploadInProgress = true;
    }
    else
    {
        m_iUploadTotalSize = 0;
        m_iUploadReceivedSize = 0;
        m_bUploadInProgress = false;
    }

    PDU* respdu = mkPDU();
    respdu->uiType = ENUM_MSG_TYPE_UPLOADFILE_INIT_RESPOND;
    memcpy(respdu->caData, &ret, sizeof(bool));
    return respdu;
}

PDU *MyTcpSocket::handleUploadContent(PDU *pdu)
{
    if(!m_bUploadInProgress || !m_uploadFile.isOpen())
    {
        return NULL;
    }

    qint64 iWriteSize = m_uploadFile.write(pdu->caMsg, pdu->uiMsgLen);
    if(iWriteSize < 0)
    {
        bool ret = false;
        m_uploadFile.close();
        m_bUploadInProgress = false;
        m_iUploadTotalSize = 0;
        m_iUploadReceivedSize = 0;
        PDU* respdu = mkPDU();
        respdu->uiType = ENUM_MSG_TYPE_UPLOADFILE_FINISH_RESPOND;
        memcpy(respdu->caData, &ret, sizeof(bool));
        return respdu;
    }

    m_iUploadReceivedSize += iWriteSize;
    if(m_iUploadReceivedSize < m_iUploadTotalSize)
    {
        return NULL;
    }

    bool ret = (m_iUploadReceivedSize == m_iUploadTotalSize);
    m_uploadFile.flush();
    m_uploadFile.close();
    m_bUploadInProgress = false;
    m_iUploadTotalSize = 0;
    m_iUploadReceivedSize = 0;

    PDU* respdu = mkPDU();
    respdu->uiType = ENUM_MSG_TYPE_UPLOADFILE_FINISH_RESPOND;
    memcpy(respdu->caData, &ret, sizeof(bool));
    return respdu;
}

void MyTcpSocket::recvMsg()
{
    qDebug()<<"recvMsg接受消息长度"<<this->bytesAvailable();
    QByteArray data = this->readAll();
    buffer.append(data);
    while(buffer.size()>=int(sizeof (PDU)))
    {
        PDU* pdu=(PDU*)buffer.data();
        if(buffer.size()<int(pdu->uiTotalLen))
        {
            break;
        }
        PDU* respdu=handleMsg(pdu);
        sendMsg(respdu);
        buffer.remove(0,pdu->uiTotalLen);
    }

}

void MyTcpSocket::ClientOffLine()
{
    operateDB::getInstance().handleOffline(m_strLoginName.toStdString().c_str());
    MyTcpServer::getInstance().removeSocket(this);
}


