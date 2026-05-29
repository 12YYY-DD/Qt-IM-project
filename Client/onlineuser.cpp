#include "client.h"
#include "onlineuser.h"
#include "ui_onlineuser.h"

OnlineUser::OnlineUser(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::OnlineUser)
{
    ui->setupUi(this);
}

OnlineUser::~OnlineUser()
{
    delete ui;
}

void OnlineUser::updateOnlineUser(QStringList namelist)
{
    ui->listWidget->clear();
    ui->listWidget->addItems(namelist);
}

void OnlineUser::on_listWidget_itemDoubleClicked(QListWidgetItem *item)
{
    QString strTraName = item->text();
    QString strCurName = Client::getinstance().m_strLoginName;
    PDU* pdu=mkPDU();
    pdu->uiType= ENUM_MSG_TYPE_ADDFRIEND_REQUEST;
    memcpy(pdu->caData,strCurName.toStdString().c_str(),32);
    memcpy(pdu->caData+32,strTraName.toStdString().c_str(),32);
    Client::getinstance().sendMsg(pdu);
}
