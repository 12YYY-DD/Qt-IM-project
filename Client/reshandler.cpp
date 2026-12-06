#include "client.h"
#include "index.h"
#include "reshandler.h"

void ResHandler::regist(const PDU *packet)
{
    Client::getinstance().notice(packet->caData[0] ? "注册成功" : "注册失败，请检查用户名是否已被使用。");
}

void ResHandler::login(const PDU *packet)
{
    auto &client = Client::getinstance();
    if (packet->caData[0]) {
        const auto name = QString::fromUtf8(QByteArray(packet->caData + 1, 32).split('\0').first());
        client.signedIn(name);
    } else {
        client.loginFailed(packet->caData[33]);
    }
}

void ResHandler::onlineuser(const PDU *packet)
{
    QStringList names;
    for (uint i = 0; i < packet->uiMsgLen / 32; ++i)
        names.append(QString::fromUtf8(QByteArray(packet->caMsg + i*32, 32).split('\0').first()));
    Index::getinstance().getFriend()->m_pOnlineuser->updateOnlineUser(names);
}
