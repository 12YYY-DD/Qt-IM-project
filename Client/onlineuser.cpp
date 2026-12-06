#include "client.h"
#include "../friendwire.h"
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
    auto &client = Client::getinstance();
    if (!client.authenticated() || item->text() == client.m_strLoginName)
        return;
    client.sendMsg(FriendWire::packet(FriendWire::Search, {{"peer",item->text()}}));
}
