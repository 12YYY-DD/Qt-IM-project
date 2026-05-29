#include "client.h"
#include "friend.h"
#include "protocol.h"
#include "ui_friend.h"
#include <QDebug>

#include <QInputDialog>
#include <QMessageBox>
#include <QListWidgetItem>

Friend::Friend(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::Friend)
{
    ui->setupUi(this);
    m_pOnlineuser=new OnlineUser;
    m_pChat = new Chat;
}

Friend::~Friend()
{
    delete ui;
    delete m_pOnlineuser;
    delete m_pChat;
}

Chat *Friend::getChat()
{
    return m_pChat;
}

void Friend::updateFriendList(const QStringList &nameList)
{
    ui->listWidget->clear();
    ui->listWidget->addItems(nameList);
}

void Friend::on_find_PB_clicked()
{
    QString strName = QInputDialog::getText(this,"查找用户","用户名：");
    qDebug()<<"strName"<<strName;
    if(strName.isEmpty())
    {
        return;
    }
    PDU* pdu = mkPDU();
    memcpy(pdu->caData,strName.toStdString().c_str(),32);
    pdu->uiType= ENUM_MSG_TYPE_FIND_REQUEST;
    Client::getinstance().sendMsg(pdu);

}

void Friend::on_onlineuser_PB_clicked()
{
    if(m_pOnlineuser->isHidden())
    {
        m_pOnlineuser->show();
    }
    PDU* pdu =mkPDU();
    pdu->uiType=ENUM_MSG_TYPE_ONLINEUSER_REQUEST;
    Client::getinstance().sendMsg(pdu);
}

void Friend::on_flush_PB_clicked()
{
    PDU* pdu = mkPDU();
    pdu->uiType = ENUM_MSG_TYPE_FLUSHFRIEND_REQUEST;
    memcpy(pdu->caData, Client::getinstance().m_strLoginName.toStdString().c_str(), 32);
    Client::getinstance().sendMsg(pdu);
}

void Friend::on_del_PB_clicked()
{
    QListWidgetItem *item = ui->listWidget->currentItem();
    if(item == NULL)
    {
        QMessageBox::information(this,"提示","请先在好友列表选择要删除的好友");
        return;
    }
    QString curName = Client::getinstance().m_strLoginName;
    QString tarName = item->text();
    if(tarName == curName)
    {
        QMessageBox::information(this,"提示","不能删除自己");
        return;
    }
    int ret = QMessageBox::question(this,"删除好友",QString("确定要删除好友 %1 吗?").arg(tarName));
    if(ret != QMessageBox::Yes)
    {
        return;
    }
    PDU* pdu = mkPDU();
    pdu->uiType = ENUM_MSG_TYPE_DELFRIEND_REQUEST;
    memcpy(pdu->caData,curName.toStdString().c_str(),32);
    memcpy(pdu->caData+32,tarName.toStdString().c_str(),32);
    Client::getinstance().sendMsg(pdu);
}

void Friend::on_chat_PB_clicked()
{
    QListWidgetItem *item = ui->listWidget->currentItem();
    if(item == NULL)
    {
        QMessageBox::information(this,"提示","请先在好友列表选择一个好友");
        return;
    }
    QString tarName = item->text();
    if(tarName == Client::getinstance().m_strLoginName)
    {
        QMessageBox::information(this,"提示","不能和自己聊天");
        return;
    }
    m_pChat->m_strChatName = tarName;
    m_pChat->setWindowTitle(QString("与 %1 聊天").arg(tarName));
    if(m_pChat->isHidden())
    {
        m_pChat->show();
    }
    m_pChat->raise();
    m_pChat->activateWindow();
}
