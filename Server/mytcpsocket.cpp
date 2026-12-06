#include "mytcpsocket.h"
#include "operatedb.h"
#include "mytcpserver.h"
#include "chatservice.h"
#include "../filewire.h"
#include "../friendwire.h"
#include <QTimer>

MyTcpSocket::MyTcpSocket() : m_pmh(new Msghandler), files(*this)
{
    auto *lease = new QTimer(this);
    lease->setSingleShot(true);
    lease->setInterval(45000);
    connect(lease, &QTimer::timeout, this, &QTcpSocket::abort);
    connect(this, &QTcpSocket::readyRead, lease, qOverload<>(&QTimer::start));
    lease->start();
}

MyTcpSocket::~MyTcpSocket()
{
    delete m_pmh;
}

void MyTcpSocket::sendMsg(PDU *pdu)
{
    if (pdu)
        write(reinterpret_cast<char *>(pdu), pdu->uiTotalLen);
    free(pdu);
}

PDU *MyTcpSocket::handleMsg(PDU *pdu)
{
    if (pdu->uiType >= FileWire::List && pdu->uiType <= FileWire::Share) {
        files.handle(pdu);
        return nullptr;
    }
    if (pdu->uiType >= FriendWire::List && pdu->uiType <= FriendWire::Ping) {
        if (pdu->uiType == FriendWire::Ping)
            return FriendWire::packet(FriendWire::Pong);
        if (m_strLoginName.isEmpty())
            return FriendWire::packet(FriendWire::Result, {{"error","请先登录"}});
        auto &server = MyTcpServer::getInstance();
        auto &db = operateDB::getInstance();
        if (pdu->uiType == FriendWire::List) {
            server.pushFriends(m_strLoginName);
            return nullptr;
        }
        const auto data = ChatWire::decode(pdu);
        if (pdu->uiType == FriendWire::Search) {
            const auto account = db.findAccount(data.value("peer").toString());
            return FriendWire::packet(FriendWire::Result, {{"search",true},{"peer",account},
                                                           {"online",server.isOnline(account)}});
        }
        const auto peer = db.findAccount(data.value("peer").toString());
        const auto reason = db.changeFriend(pdu->uiType, m_strLoginName, peer,
                                             data.value("accept").toBool(), data.value("id").toString());
        if (reason.isEmpty()) {
            server.pushFriends(m_strLoginName);
            server.pushFriends(peer);
        }
        return FriendWire::packet(FriendWire::Result, {{"operation",int(pdu->uiType)},{"error",reason}});
    }

    m_pmh->pdu = pdu;
    switch (pdu->uiType) {
    case ChatWire::Send:
    case ChatWire::Sync:
    case ChatWire::Received:
    case ChatWire::Read:
        ChatService::handle(*this, pdu);
        break;
    case ENUM_MSG_TYPE_REGIST_REQUEST:
        if (m_strLoginName.isEmpty())
            return m_pmh->regist();
        break;
    case ENUM_MSG_TYPE_LOGIN_REQUEST:
        if (m_strLoginName.isEmpty())
            return m_pmh->login(m_strLoginName);
        break;
    case ENUM_MSG_TYPE_ONLINEUSER_REQUEST:
        if (!m_strLoginName.isEmpty()) {
            const auto accounts = MyTcpServer::getInstance().onlineAccounts();
            auto *reply = mkPDU(accounts.size() * 32);
            for (qsizetype i = 0; i < accounts.size(); ++i) {
                const auto name = accounts[i].toUtf8();
                memcpy(reply->caMsg + i * 32, name.constData(), qMin<qsizetype>(32, name.size()));
            }
            reply->uiType = ENUM_MSG_TYPE_ONLINEUSER_RESPOND;
            return reply;
        }
        break;
    }
    return nullptr;
}

void MyTcpSocket::recvMsg()
{
    buffer.append(readAll());
    while (buffer.size() >= qsizetype(sizeof(PDU))) {
        const auto *header = reinterpret_cast<const PDU *>(buffer.constData());
        if (header->uiTotalLen < sizeof(PDU) || header->uiTotalLen > 16 * 1024 * 1024 ||
            header->uiMsgLen != header->uiTotalLen - sizeof(PDU)) {
            buffer.clear();
            abort();
            return;
        }
        if (buffer.size() < header->uiTotalLen)
            return;
        QByteArray frame = buffer.left(header->uiTotalLen);
        buffer.remove(0, frame.size());
        sendMsg(handleMsg(reinterpret_cast<PDU *>(frame.data())));
    }
}

void MyTcpSocket::ClientOffLine()
{
    MyTcpServer::getInstance().removeSocket(this);
    ChatService::archive(m_strLoginName);
}
