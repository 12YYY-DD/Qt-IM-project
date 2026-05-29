#include "msghandler.h"
#include "operatedb.h"
#include "mytcpserver.h"
#include "server.h"
#include <QDebug>
#include <QDir>
Msghandler::Msghandler()
{

}

PDU *Msghandler::regist()
{
    char caName[32]={"\0"};
    char caPwd[32]={"\0"};
    memcpy(caName,pdu->caData,32);
    memcpy(caPwd,pdu->caData+32,32);
    bool ret =operateDB::getInstance().handleRegist(caName,caPwd);
    qDebug()<<"regist ret"<<ret;
    if(ret)
    {
        QDir dir;
        dir.mkpath(QString("%1/%2").arg(Server::getinstance().m_strRootPath).arg(caName));
        qDebug()<<"创建用户目录"<<QString("%1/%2").arg(Server::getinstance().m_strRootPath).arg(caName);
    }
    PDU* respdu=mkPDU();
    memcpy(respdu->caData,&ret,sizeof(bool));
    respdu->uiType=ENUM_MSG_TYPE_REGIST_RESPOND;
    return respdu;
}

PDU *Msghandler::login(QString &strName)
{
    char caName[32]={"\0"};
    char caPwd[32]={"\0"};
    memcpy(caName,pdu->caData,32);
    memcpy(caPwd,pdu->caData+32,32);
    bool ret =operateDB::getInstance().handleLogin(caName,caPwd);
    qDebug()<<"login ret"<<ret;
    if(ret)
    {
        strName=caName;
        QDir dir;
        dir.mkpath(QString("%1/%2").arg(Server::getinstance().m_strRootPath).arg(caName));
    }
    PDU* respdu=mkPDU();
    memcpy(respdu->caData,&ret,sizeof(bool));
    respdu->uiType=ENUM_MSG_TYPE_LOGIN_RESPOND;
    return respdu;
}

PDU *Msghandler::finduser()
{
    char caName[32]={"\0"};
    memcpy(caName,pdu->caData,32);
    int ret =operateDB::getInstance().handleFind(caName);
    qDebug()<<"login ret"<<ret;
    PDU* respdu=mkPDU();
    memcpy(respdu->caData,&ret,sizeof(int));
    respdu->uiType=ENUM_MSG_TYPE_FIND_RESPOND;
    return respdu;
}

PDU *Msghandler::onlineuser()
{
    QStringList ret = operateDB::getInstance().handleOnlineUser();
    qDebug()<<"User ret"<<ret.size();
    PDU* respdu=mkPDU(ret.size()*32);
    for(int i=0;i<ret.size();i++)
    {
        memcpy(respdu->caMsg+i*32,ret[i].toStdString().c_str(),32);
    }
    respdu->uiType=ENUM_MSG_TYPE_ONLINEUSER_RESPOND;
    return respdu;
}

PDU *Msghandler::flushfriend()
{
    char caName[32]={"\0"};
    memcpy(caName,pdu->caData,32);
    QStringList ret = operateDB::getInstance().handleFlushFriend(caName);
    PDU* respdu=mkPDU(ret.size()*32);
    for(int i=0;i<ret.size();i++)
    {
        memcpy(respdu->caMsg+i*32,ret[i].toStdString().c_str(),32);
    }
    respdu->uiType=ENUM_MSG_TYPE_FLUSHFRIEND_RESPOND;
    return respdu;
}

PDU *Msghandler::addfriend()
{
    char caCurName[32]={"\0"};
    char caTarName[32]={"\0"};
    memcpy(caCurName,pdu->caData,32);
    memcpy(caTarName,pdu->caData+32,32);
    int ret =operateDB::getInstance().handleAddfriend(caCurName,caTarName);
    qDebug()<<"addfriend ret"<<ret;
    if(ret==1)
    {
        MyTcpServer::getInstance().resend(caTarName,pdu);
        return NULL;
    }
    PDU* respdu=mkPDU();
    memcpy(respdu->caData,&ret,sizeof(int));
    respdu->uiType=ENUM_MSG_TYPE_ADDFRIEND_RESPOND;
    return respdu;
}

PDU *Msghandler::delfriend()
{
    char caCurName[32]={"\0"};
    char caTarName[32]={"\0"};
    memcpy(caCurName,pdu->caData,32);
    memcpy(caTarName,pdu->caData+32,32);
    bool ret = operateDB::getInstance().handleDelFriend(caCurName,caTarName);
    PDU* respdu = mkPDU();
    memcpy(respdu->caData,&ret,sizeof(bool));
    respdu->uiType = ENUM_MSG_TYPE_DELFRIEND_RESPOND;
    return respdu;
}

PDU *Msghandler::chat()
{
    char caTarName[32]={"\0"};
    memcpy(caTarName,pdu->caData+32,32);
    MyTcpServer::getInstance().resend(caTarName,pdu);
    return NULL;
}

PDU *Msghandler::addfriendagree()
{
    char caCurName[32]={"\0"};
    char caTarName[32]={"\0"};
    memcpy(caCurName,pdu->caData,32);
    memcpy(caTarName,pdu->caData+32,32);
    bool ret =operateDB::getInstance().handleAddfriendAgree(caCurName,caTarName);
    qDebug()<<"addfriend ret"<<ret;
    PDU* respdu=mkPDU();
    memcpy(respdu->caData,&ret,sizeof(bool));
    respdu->uiType=ENUM_MSG_TYPE_ADDFRIENDAGREE_RESPOND;
    MyTcpServer::getInstance().resend(caCurName,respdu);
    return respdu;
}

PDU *Msghandler::createfile()
{
    char fileName[32]={"\0"};
    memcpy(fileName,pdu->caData,32);
    QString strDirName=QString("%1/%2").arg(pdu->caMsg).arg(fileName);
    QDir dir;
    bool ret =dir.mkpath(strDirName);
    qDebug()<<"mkdir ret"<<ret;
    PDU* respdu=mkPDU();
    memcpy(respdu->caData,&ret,sizeof(bool));
    respdu->uiType=ENUM_MSG_TYPE_CREATEFILE_RESPOND;
    return respdu;
}

PDU *Msghandler::flushfile()
{
    QDir dir(pdu->caMsg);
    QFileInfoList fileInfoList=dir.entryInfoList();
    PDU* respdu=mkPDU(sizeof(FileInfo) * (fileInfoList.size() - 2));
    respdu->uiType=ENUM_MSG_TYPE_FLUSHFILE_RESPOND;
    int indexyou=0;
    for(int i=0;i<fileInfoList.size();i++)
    {
        if(fileInfoList[i].fileName()=="."||fileInfoList[i].fileName()=="..")
        {
            continue;
        }
        FileInfo* pFileInfo=(FileInfo*)respdu->caMsg+indexyou;
        memset(pFileInfo->caName, 0, 32);
        QByteArray nameBytes = fileInfoList[i].fileName().toUtf8();
        int copyLen = qMin(nameBytes.size(), 31);
        memcpy(pFileInfo->caName, nameBytes.constData(), copyLen);
        if(fileInfoList[i].isDir())
        {
            pFileInfo->uiType=0;
        }
        else
        {
            pFileInfo->uiType=1;
        }
        qDebug()<<"caName"<<pFileInfo->caName<<"uiType"<<pFileInfo->uiType;
        indexyou++;
    }
    return respdu;
}

PDU *Msghandler::delfile()
{
    char* pPath=pdu->caMsg;
    uint uiType=0;
    memcpy(&uiType,pdu->caData,sizeof (uint));
    qDebug() << "pPath:" << pPath << "uiType:" << uiType;
    bool ret;
    if(uiType==0)
    {
        QDir dir(pPath);
        ret=dir.removeRecursively();
        qDebug()<<"ret"<<ret;
    }
    else
    {
        QFile file(pPath);
        ret=file.remove();
        qDebug()<<"ret"<<ret;
    }
    PDU* respdu=mkPDU();
    memcpy(respdu->caData,&ret,sizeof (bool));
    respdu->uiType=ENUM_MSG_TYPE_DELFILE_RESPOND;
    return respdu;
}

PDU *Msghandler::rename()
{
    char* oldPath=pdu->caMsg;
    char oldFileName[32]={"\0"};
    char newFileName[32]={"\0"};
    memcpy(oldFileName,pdu->caData,32);
    memcpy(newFileName,pdu->caData+32,32);
    QString absolute = QFileInfo(QString(oldPath)).absolutePath();
    QString newPath=QString("%1/%2").arg(absolute).arg(newFileName);
    PDU* respdu=mkPDU();
    respdu->uiType=ENUM_MSG_TYPE_RENAME_RESPOND;
    QDir dir;
    bool ret=dir.rename(oldPath,newPath);
    memcpy(respdu->caData,&ret,sizeof (bool));
    return respdu;
}
