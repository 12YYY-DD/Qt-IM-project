#include "chat.h"
#include "ui_chat.h"
#include "client.h"
#include "protocol.h"

#include <QMessageBox>

Chat::Chat(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::Chat)
{
    ui->setupUi(this);
}

Chat::~Chat()
{
    delete ui;
}

void Chat::showMsg(QString strMsg)
{
    ui->chatHistory_TB->append(strMsg);
}

void Chat::on_send_PB_clicked()
{
    if(m_strChatName.isEmpty())
    {
        QMessageBox::information(this,"提示","请先选择聊天好友");
        return;
    }
    QString strMsg = ui->message_LE->text().trimmed();
    if(strMsg.isEmpty())
    {
        return;
    }
    QByteArray msgData = strMsg.toUtf8();
    PDU *pdu = mkPDU(msgData.size()+1);
    pdu->uiType = ENUM_MSG_TYPE_CHAT_REQUEST;
    memcpy(pdu->caData,Client::getinstance().m_strLoginName.toStdString().c_str(),32);
    memcpy(pdu->caData+32,m_strChatName.toStdString().c_str(),32);
    memcpy(pdu->caMsg,msgData.constData(),msgData.size());
    pdu->caMsg[msgData.size()]='\0';
    Client::getinstance().sendMsg(pdu);

    showMsg(QString("我: %1").arg(strMsg));
    ui->message_LE->clear();
}
