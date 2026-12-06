#include "chatservice.h"
#include "mytcpserver.h"
#include "operatedb.h"
#include "../chatwire.h"

#include <QSqlError>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QUuid>

namespace {
constexpr int pageSize = 64;
const QString fields = QStringLiteral(
        "m.id,sender,recipient,IF(packed,UNCOMPRESS(body),body),token,is_read,delivered,f.name,f.size");
const QString messages = " FROM im_messages m LEFT JOIN im_file_shares f ON f.message_id=m.id ";
const QString friends = " FROM user_info s JOIN user_info r ON r.name=? "
    "WHERE s.name=? AND s.id<>r.id AND EXISTS(SELECT 1 FROM friend f WHERE "
    "(f.user_id=s.id AND f.friend_id=r.id) OR (f.friend_id=s.id AND f.user_id=r.id))";

bool execute(QSqlQuery &q, const QString &sql, const QVariantList &values)
{
    if (q.prepare(sql)) {
        for (const QVariant &v : values)
            q.addBindValue(v);
        if (q.exec())
            return true;
    }
    qWarning() << "Chat database operation failed:" << q.lastError().nativeErrorCode();
    return false;
}

QJsonObject message(const QSqlQuery &q)
{
    QJsonObject row{{"id", q.value(0).toString()}, {"from", q.value(1).toString()},
            {"to", q.value(2).toString()}, {"body", QString::fromUtf8(q.value(3).toByteArray())},
            {"token", q.value(4).toString()}, {"read", q.value(5).toBool()},
            {"delivered", q.value(6).toBool()}};
    if (!q.isNull(7)) {
        row.insert("fileName", q.value(7).toString());
        row.insert("fileSize", q.value(8).toString());
    }
    return row;
}

void fail(MyTcpSocket &socket, const QString &reason, const QString &token = {}, bool retryable = false)
{
    socket.sendMsg(ChatWire::packet(ChatWire::Error, {{"reason", reason}, {"token", token}, {"retryable",retryable}}));
}

void acceptMessage(MyTcpSocket &socket, const QJsonObject &data)
{
    const QString sender = socket.m_strLoginName;
    const QString peer = data.value("to").toString();
    const QString token = data.value("token").toString();
    const QByteArray body = data.value("body").toString().toUtf8();
    if (QUuid(token).isNull() || body.isEmpty() || body.size() > 128 * 1024 || peer == sender) {
        fail(socket, "消息内容或收件人无效", token);
        return;
    }
    QSqlQuery q;
    // An already committed message still gets a receipt after the relationship changes.
    const QString lookup = "SELECT " + fields + messages + "WHERE sender=? AND token=?";
    if (!execute(q, lookup, {sender,token})) {
        fail(socket, "数据库暂时不可用，消息保存在本机", token, true);
        return;
    }
    if (q.next()) {
        ChatService::deliver(socket, message(q));
        return;
    }
    q.finish();
    if (!operateDB::getInstance().canSend(sender, peer, data.value("epoch").toString())) {
        fail(socket, "对方暂时不是你的好友，或发送时的好友关系已经结束", token);
        return;
    }
    const QString insert = "INSERT INTO im_messages(sender,recipient,body,token) "
                           "SELECT s.name,r.name,?,?" + friends +
                           " ON DUPLICATE KEY UPDATE id=im_messages.id";
    if (!execute(q, insert, {body, token, peer, sender}) ||
        !execute(q, "SELECT " + fields + messages + "WHERE sender=? AND token=?", {sender, token})) {
        fail(socket, "数据库暂时不可用，消息保存在本机", token, true);
        return;
    }
    if (!q.next()) {
        fail(socket, "对方暂时不是你的好友", token);
        return;
    }
    ChatService::deliver(socket, message(q));
}

void sync(MyTcpSocket &socket, qint64 after)
{
    QSqlQuery q;
    const QString owner = socket.m_strLoginName;
    if (!execute(q, "SELECT " + fields + messages + "WHERE m.id>? "
                    "AND (sender=? OR recipient=?) ORDER BY id LIMIT 64", {after, owner, owner})) {
        socket.sendMsg(ChatWire::packet(ChatWire::Error, {{"reason","暂时无法同步聊天记录"},{"sync",true}}));
        return;
    }
    int count = 0;
    QString last;
    while (q.next()) {
        QJsonObject row = message(q);
        row.insert("sync",true);
        socket.sendMsg(ChatWire::packet(ChatWire::Message, row));
        last = row.value("id").toString();
        ++count;
    }
    if (count == pageSize)
        socket.sendMsg(ChatWire::packet(ChatWire::NextPage, {{"after", last}}));
    else
        socket.sendMsg(ChatWire::packet(ChatWire::SyncDone));
}
}

bool ChatService::initialize()
{
    QSqlQuery q;
    if (q.exec("CREATE TABLE IF NOT EXISTS im_messages ("
               "id BIGINT NOT NULL AUTO_INCREMENT PRIMARY KEY,"
               "sender VARCHAR(32) NOT NULL,recipient VARCHAR(32) NOT NULL,"
               "token CHAR(36) NOT NULL,body MEDIUMBLOB NOT NULL,"
               "delivered BOOLEAN NOT NULL DEFAULT 0,is_read BOOLEAN NOT NULL DEFAULT 0,"
               "packed BOOLEAN NOT NULL DEFAULT 0, UNIQUE KEY(sender,token),"
               "KEY inbox(recipient,delivered,id), KEY history_in(recipient,id), KEY history_out(sender,id)"
               ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4"))
        return true;
    qCritical() << "Cannot initialize chat storage:" << q.lastError().text();
    return false;
}

void ChatService::handle(MyTcpSocket &socket, const PDU *p)
{
    const QString owner = socket.m_strLoginName;
    if (owner.isEmpty()) {
        fail(socket, "请先登录");
        return;
    }
    const QJsonObject data = ChatWire::decode(p);
    const qint64 id = data.value("id").toString().toLongLong();
    QSqlQuery q;
    switch (p->uiType) {
    case ChatWire::Send:
        acceptMessage(socket, data);
        break;
    case ChatWire::Sync:
        sync(socket, data.value("after").toString().toLongLong());
        break;
    case ChatWire::Received:
        if (!execute(q, "UPDATE im_messages SET delivered=1 WHERE id=? AND recipient=? AND delivered=0", {id,owner}))
            fail(socket, "收件确认暂未同步");
        else
            socket.sendMsg(ChatWire::packet(ChatWire::Receipt, {{"id",QString::number(id)},{"read",false}}));
        break;
    case ChatWire::Read:
        if (!execute(q, "UPDATE im_messages SET is_read=1 WHERE recipient=? AND sender=? AND id=? AND is_read=0",
                     {owner, data.value("peer").toString(), id}))
            fail(socket, "已读状态暂未同步");
        else
            socket.sendMsg(ChatWire::packet(ChatWire::Receipt, {{"id",QString::number(id)},{"read",true}}));
        break;
    }
}

QJsonObject ChatService::sharedMessage(MyTcpSocket &socket, const QString &token)
{
    QSqlQuery q;
    if (execute(q, "SELECT " + fields + messages + "WHERE sender=? AND token=? AND f.message_id IS NOT NULL",
                {socket.m_strLoginName,token}) && q.next())
        return message(q);
    return {};
}

QJsonObject ChatService::saveShare(MyTcpSocket &socket, const QString &peer, const QString &token,
                                 const QString &snapshot, const QString &name, qint64 size)
{
    auto db = QSqlDatabase::database();
    if (!db.transaction())
        return {};
    QSqlQuery q(db);
    const bool stored = execute(q, "INSERT INTO im_messages(sender,recipient,body,token) "
                                   "SELECT s.name,r.name,?,?" + friends,
                                {name.toUtf8(),token,peer,socket.m_strLoginName})
                    && q.numRowsAffected() == 1
                    && execute(q, "INSERT INTO im_file_shares(message_id,snapshot,name,size) VALUES(?,?,?,?)",
                               {q.lastInsertId(),snapshot,name,size});
    const auto row = stored ? sharedMessage(socket, token) : QJsonObject();
    if (!row.isEmpty() && db.commit())
        return row;
    db.rollback();
    return {};
}

void ChatService::deliver(MyTcpSocket &socket, const QJsonObject &row)
{
    socket.sendMsg(ChatWire::packet(ChatWire::Message, row));
    if (!row.value("delivered").toBool()) {
        MyTcpServer::getInstance().resend(row.value("to").toString(), ChatWire::packet(ChatWire::Message, row));
    }
}

void ChatService::archive(const QString &account)
{
    if (account.isEmpty())
        return;
    QSqlQuery q;
    execute(q, "UPDATE im_messages SET body=COMPRESS(body),packed=1 "
               "WHERE packed=0 AND (sender=? OR recipient=?)", {account, account});
}
