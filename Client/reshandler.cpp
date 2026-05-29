#include "client.h"
#include "index.h"
#include "reshandler.h"

#include <QMessageBox>

void ResHandler::regist()
{
    bool ret;
    memcpy(&ret,pdu->caData,sizeof(bool));
    if(ret)
    {
        QMessageBox::information(&Client::getinstance(),"提示","注册成功");
    }
    else
    {
        QMessageBox::information(&Client::getinstance(),"提示","注册失败");
    }
}

void ResHandler::login()
{
    bool ret;
    memcpy(&ret,pdu->caData,sizeof(bool));
    if(ret)
    {
        Index::getinstance().setWindowTitle(QString("账号: %1").arg(Client::getinstance().m_strLoginName));
        Index::getinstance().show();
        Client::getinstance().hide();

        PDU* refreshPdu = mkPDU();
        refreshPdu->uiType = ENUM_MSG_TYPE_FLUSHFRIEND_REQUEST;
        memcpy(refreshPdu->caData, Client::getinstance().m_strLoginName.toStdString().c_str(), 32);
        Client::getinstance().sendMsg(refreshPdu);
    }
    else
    {
        QMessageBox::information(&Client::getinstance(),"提示","登录失败");
    }
}

void ResHandler::finduser()
{
    int ret;
    memcpy(&ret,pdu->caData,sizeof(int));
    if(ret==2)
    {

        QMessageBox::information(&Index::getinstance(),"提示","该用户不存在");
    }
    else if(ret==0)
    {
        QMessageBox::information(&Index::getinstance(),"提示","该用户不在线");
    }
    else if(ret==1)
    {
         QMessageBox::information(&Index::getinstance(),"提示","该用户在线");
    }
}

void ResHandler::onlineuser()
{
    int iSize=pdu->uiMsgLen/32;
    char caTmp[32]={'\0'};
    QStringList namelist;
    for(int i=0;i<iSize;i++)
    {
        memcpy(caTmp,pdu->caMsg+i*32,32);
        namelist.append(caTmp);
    }
    Index::getinstance().getFriend()->m_pOnlineuser->updateOnlineUser(namelist);
}

void ResHandler::flushfriend()
{
    int iSize=pdu->uiMsgLen/32;
    char caTmp[32]={'\0'};
    QStringList namelist;
    for(int i=0;i<iSize;i++)
    {
        memset(caTmp,0,32);
        memcpy(caTmp,pdu->caMsg+i*32,32);
        namelist.append(caTmp);
    }
    Index::getinstance().getFriend()->updateFriendList(namelist);
}

void ResHandler::addfriend()
{
    int ret;
    memcpy(&ret,pdu->caData,sizeof(int));
    if(ret==-2)
    {

        QMessageBox::information(&Index::getinstance(),"提示","该用户已是好友");
    }
    else if(ret==0)
    {
        QMessageBox::information(&Index::getinstance(),"提示","该用户不在线");
    }

}

void ResHandler::delfriend()
{
    bool ret = false;
    memcpy(&ret,pdu->caData,sizeof(bool));
    if(ret)
    {
        QMessageBox::information(&Index::getinstance(),"提示","删除好友成功");
        PDU* refreshPdu = mkPDU();
        refreshPdu->uiType = ENUM_MSG_TYPE_FLUSHFRIEND_REQUEST;
        memcpy(refreshPdu->caData, Client::getinstance().m_strLoginName.toStdString().c_str(), 32);
        Client::getinstance().sendMsg(refreshPdu);
    }
    else
    {
        QMessageBox::information(&Index::getinstance(),"提示","删除好友失败或双方并非好友");
    }
}

void ResHandler::chat()
{
    char caCurName[32] = {'\0'};
    memcpy(caCurName,pdu->caData,32);
    QString curName = caCurName;
    QString strMsg = QString::fromUtf8(pdu->caMsg);

    Chat *pChat = Index::getinstance().getFriend()->getChat();
    pChat->m_strChatName = curName;
    pChat->setWindowTitle(QString("与 %1 聊天").arg(curName));
    if(pChat->isHidden())
    {
        pChat->show();
    }
    pChat->showMsg(QString("%1: %2").arg(curName).arg(strMsg));
}

void ResHandler::addfriendresend()
{
    char caName[32]={'\0'};
    memcpy(caName,pdu->caData,32);
    int ret=QMessageBox::question(&Index::getinstance(),"添加好友",QString("是否同意%1的添加申请?").arg(caName));
    if(ret!=QMessageBox::Yes)
    {
        return;
    }
    PDU* respdu=mkPDU();
    respdu->uiType = ENUM_MSG_TYPE_ADDFRIENDAGREE_REQUEST;
    memcpy(respdu->caData,pdu->caData,64);
    Client::getinstance().sendMsg(respdu);
}

void ResHandler::addfriendagree()
{
    bool ret;
    memcpy(&ret,pdu->caData,sizeof(bool));
    if(ret)
    {
        QMessageBox::information(&Index::getinstance(),"提示","添加好友成功成功");
        PDU* refreshPdu = mkPDU();
        refreshPdu->uiType = ENUM_MSG_TYPE_FLUSHFRIEND_REQUEST;
        memcpy(refreshPdu->caData, Client::getinstance().m_strLoginName.toStdString().c_str(), 32);
        Client::getinstance().sendMsg(refreshPdu);
    }
    else
    {
        QMessageBox::information(&Index::getinstance(),"提示","添加好友失败");
    }
}

void ResHandler::createmkdir()
{
    bool ret;
    memcpy(&ret,pdu->caData,sizeof(bool));
    if(ret)
    {
        QMessageBox::information(&Index::getinstance(),"提示","创建文件夹成功");
        QString curPath = Index::getinstance().getFile()->m_strCurPath;
        PDU* refreshPdu = mkPDU(curPath.toStdString().size() + 1);
        refreshPdu->uiType = ENUM_MSG_TYPE_FLUSHFILE_REQUEST;
        memcpy(refreshPdu->caMsg, curPath.toStdString().c_str(), curPath.toStdString().size() + 1);
        Client::getinstance().sendMsg(refreshPdu);
    }
    else
    {
        QMessageBox::information(&Index::getinstance(),"提示","创建文件夹失败");
    }
}

void ResHandler::flushfile()
{
    int iCount=pdu->uiMsgLen/sizeof (FileInfo);
     QList<FileInfo*> pFileList;
    for(int i=0;i<iCount;i++)
    {
        FileInfo* pFileInfo=new FileInfo;
        memcpy(pFileInfo,pdu->caMsg+i*sizeof (FileInfo),sizeof (FileInfo));
        pFileList.append(pFileInfo);
    }
    Index::getinstance().getFile()->updateFileList(pFileList);
}

void ResHandler::delfile()
{
    bool ret = 0;
    memcpy(&ret, pdu->caData, sizeof(bool)); // 获取删除结果

    if (ret)
    {
        QMessageBox::information(&Index::getinstance(), "删除成功", "文件或目录已成功删除！");
        QString curPath = Index::getinstance().getFile()->m_strCurPath;
        PDU* refreshPdu = mkPDU(curPath.toStdString().size() + 1);
        refreshPdu->uiType = ENUM_MSG_TYPE_FLUSHFILE_REQUEST;
        memcpy(refreshPdu->caMsg, curPath.toStdString().c_str(), curPath.toStdString().size() + 1);
        Client::getinstance().sendMsg(refreshPdu);
    }
    else
    {
        QMessageBox::warning(&Index::getinstance(), "删除失败", "删除操作失败，请检查文件或目录是否存在！");
    }
}

void ResHandler::rename()
{
    bool ret = false;
    memcpy(&ret, pdu->caData, sizeof(bool));

    if (ret)
    {
        QMessageBox::information(&Index::getinstance(), "提示", "重命名成功");
        QString curPath = Index::getinstance().getFile()->m_strCurPath;
        PDU* refreshPdu = mkPDU(curPath.toStdString().size() + 1);
        refreshPdu->uiType = ENUM_MSG_TYPE_FLUSHFILE_REQUEST;
        memcpy(refreshPdu->caMsg, curPath.toStdString().c_str(), curPath.toStdString().size() + 1);
        Client::getinstance().sendMsg(refreshPdu);
    }
    else
    {
        QMessageBox::warning(&Index::getinstance(), "重命名失败", "文件或目录重命名失败！");
    }
}

void ResHandler::uploadfileinit()
{
    bool ret = false;
    memcpy(&ret, pdu->caData, sizeof(bool));
    if(ret)
    {
        Index::getinstance().getFile()->uploadFile();
    }
    else
    {
        QMessageBox::warning(&Index::getinstance(), "上传失败", "服务器初始化上传失败");
    }
}

void ResHandler::uploadfilefinish()
{
    bool ret = false;
    memcpy(&ret, pdu->caData, sizeof(bool));
    if(ret)
    {
        QMessageBox::information(&Index::getinstance(), "提示", "文件上传完成");
        QString curPath = Index::getinstance().getFile()->m_strCurPath;
        PDU* refreshPdu = mkPDU(curPath.toStdString().size() + 1);
        refreshPdu->uiType = ENUM_MSG_TYPE_FLUSHFILE_REQUEST;
        memcpy(refreshPdu->caMsg, curPath.toStdString().c_str(), curPath.toStdString().size() + 1);
        Client::getinstance().sendMsg(refreshPdu);
    }
    else
    {
        QMessageBox::warning(&Index::getinstance(), "上传失败", "服务器写入文件失败");
    }
}




ResHandler::ResHandler()
{
}
