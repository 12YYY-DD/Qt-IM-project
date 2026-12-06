#include "chatcache.h"
#include <QCryptographicHash>
#include <QDir>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QStandardPaths>
#include <QUuid>
#include <QVariant>

bool ChatCache::open(const QString &server, const QString &account)
{
    owner = account;
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/chats";
    if (!QDir().mkpath(folder))
        return false;
    const QByteArray key = QCryptographicHash::hash((server + "/" + account).toUtf8(), QCryptographicHash::Sha256).toHex();
    db = QSqlDatabase::contains("chat-cache") ? QSqlDatabase::database("chat-cache", false)
                                               : QSqlDatabase::addDatabase("QSQLITE", "chat-cache");
    db.close();
    db.setDatabaseName(folder + "/" + key + ".sqlite");
    if (!db.open())
        return false;
    QSqlQuery q(db);
    const bool tables = q.exec("PRAGMA synchronous=FULL") &&
           q.exec("CREATE TABLE IF NOT EXISTS messages(id INTEGER PRIMARY KEY,peer TEXT NOT NULL,"
                  "outgoing INTEGER NOT NULL,body TEXT NOT NULL,unread INTEGER NOT NULL)") &&
           q.exec("CREATE INDEX IF NOT EXISTS conversation ON messages(peer,id)") &&
           q.exec("CREATE TABLE IF NOT EXISTS outbox(token TEXT PRIMARY KEY,peer TEXT NOT NULL,"
                  "body TEXT NOT NULL,failed INTEGER NOT NULL DEFAULT 0)");
    if (!tables)
        return false;
    if (!db.record("outbox").contains("file_path") && !q.exec("ALTER TABLE outbox ADD COLUMN file_path TEXT"))
        return false;
    if (!db.record("outbox").contains("epoch") &&
        !q.exec("ALTER TABLE outbox ADD COLUMN epoch TEXT NOT NULL DEFAULT '0'"))
        return false;
    return q.exec("CREATE TABLE IF NOT EXISTS message_files(id INTEGER PRIMARY KEY, name TEXT NOT NULL, size INTEGER NOT NULL)") &&
           q.exec("CREATE TABLE IF NOT EXISTS chat_sync(id INTEGER PRIMARY KEY CHECK(id=1),cursor INTEGER NOT NULL)") &&
           q.exec("CREATE TABLE IF NOT EXISTS receipts(id INTEGER NOT NULL,kind INTEGER NOT NULL,peer TEXT NOT NULL,"
                  "PRIMARY KEY(id,kind))");
}

bool ChatCache::save(const QJsonObject &m)
{
    const qint64 id = m.value("id").toString().toLongLong();
    const bool outgoing = m.value("from").toString() == owner;
    if (id <= 0 || (!outgoing && m.value("to").toString() != owner) || !db.transaction())
        return false;
    QSqlQuery q(db);
    q.prepare("INSERT INTO messages(id,peer,outgoing,body,unread) VALUES(?,?,?,?,?) "
              "ON CONFLICT(id) DO UPDATE SET unread=MIN(messages.unread,excluded.unread)");
    q.addBindValue(id);
    q.addBindValue(m.value(outgoing ? "to" : "from").toString());
    q.addBindValue(int(outgoing));
    q.addBindValue(m.value("body").toString());
    q.addBindValue(int(!outgoing && !m.value("read").toBool()));
    bool ok = q.exec();
    if (ok && m.contains("fileName")) {
        q.prepare("INSERT OR REPLACE INTO message_files(id,name,size) VALUES(?,?,?)");
        q.addBindValue(id);
        q.addBindValue(m.value("fileName").toString());
        q.addBindValue(m.value("fileSize").toString().toLongLong());
        ok = q.exec();
    }
    if (ok && outgoing) {
        q.prepare("DELETE FROM outbox WHERE token=?");
        q.addBindValue(m.value("token").toString());
        ok = q.exec();
    }
    if (ok && !outgoing && !m.value("delivered").toBool()) {
        q.prepare("INSERT OR IGNORE INTO receipts(id,kind,peer) VALUES(?,0,?)");
        q.addBindValue(id);
        q.addBindValue(m.value("from").toString());
        ok = q.exec();
    }
    if (ok && !outgoing && !m.value("read").toBool()) {
        q.prepare("INSERT OR IGNORE INTO receipts(id,kind,peer) SELECT id,1,peer FROM messages WHERE id=? AND unread=0");
        q.addBindValue(id);
        ok = q.exec();
    }
    if (ok && m.value("sync").toBool()) {
        q.prepare("INSERT INTO chat_sync(id,cursor) VALUES (1,?) ON CONFLICT(id) DO UPDATE SET cursor=MAX(cursor,excluded.cursor)");
        q.addBindValue(id);
        ok = q.exec();
    }
    if (ok && db.commit())
        return true;
    db.rollback();
    return false;
}

QJsonObject ChatCache::enqueue(const QString &peer, const QString &body, const QString &epoch, const QString &filePath)
{
    const QString token = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QSqlQuery q(db);
    q.prepare("INSERT INTO outbox(token,peer,body,file_path,epoch) VALUES(?,?,?,?,?)");
    q.addBindValue(token);
    q.addBindValue(peer);
    q.addBindValue(body);
    q.addBindValue(filePath);
    q.addBindValue(epoch);
    if (!q.exec())
        return {};
    QJsonObject draft{{"token",token}, {"to",peer}, {"body",body},{"epoch",epoch}};
    if (!filePath.isEmpty())
        draft.insert("path", filePath);
    return draft;
}

QList<QJsonObject> ChatCache::pending() const
{
    QList<QJsonObject> result;
    QSqlQuery q(db);
    if (q.exec("SELECT token,peer,body,file_path,epoch FROM outbox WHERE failed=0 ORDER BY rowid")) {
        while (q.next()) {
            QJsonObject draft{{"token",q.value(0).toString()}, {"to",q.value(1).toString()},
                              {"body",q.value(2).toString()},{"epoch",q.value(4).toString()}};
            const QString path = q.value(3).toString();
            if (!path.isEmpty())
                draft.insert("path", path);
            result.append(draft);
        }
    }
    return result;
}

void ChatCache::reject(const QString &token)
{
    QSqlQuery q(db);
    q.prepare("UPDATE outbox SET failed=1 WHERE token=?");
    q.addBindValue(token);
    q.exec();
}

QList<QJsonObject> ChatCache::history(const QString &peer, int limit) const
{
    QList<QJsonObject> result;
    QSqlQuery q(db);
    q.prepare("SELECT * FROM (SELECT outgoing,body,m.id,f.name,f.size FROM messages m "
              "LEFT JOIN message_files f ON f.id=m.id WHERE peer=? ORDER BY m.id DESC LIMIT ?) ORDER BY id");
    q.addBindValue(peer);
    q.addBindValue(limit);
    if (q.exec()) {
        while (q.next()) {
            QJsonObject row{{"author",q.value(0).toBool() ? QStringLiteral("我（已发送）") : peer},
                            {"body",q.value(1).toString()}};
            if (!q.isNull(3)) {
                row.insert("id", q.value(2).toString());
                row.insert("fileName", q.value(3).toString());
                row.insert("fileSize", q.value(4).toString());
            }
            result.append(row);
        }
    }
    q.prepare("SELECT * FROM (SELECT failed,body,file_path,rowid FROM outbox WHERE peer=? ORDER BY rowid DESC LIMIT ?) ORDER BY rowid");
    q.addBindValue(peer);
    q.addBindValue(limit);
    if (q.exec()) {
        while (q.next()) {
            const QString author = q.value(0).toBool() ? QStringLiteral("我（发送失败）") : QStringLiteral("我（待确认）");
            const QString prefix = q.value(2).toString().isEmpty() ? QString() : QStringLiteral("文件 ");
            result.append(QJsonObject{{"author",author},{"body",prefix+q.value(1).toString()}});
        }
    }
    return result;
}

int ChatCache::unread(const QString &peer) const
{
    QSqlQuery q(db);
    q.prepare("SELECT COUNT(*) FROM messages WHERE peer=? AND unread=1");
    q.addBindValue(peer);
    return q.exec() && q.next() ? q.value(0).toInt() : 0;
}

QList<qint64> ChatCache::markRead(const QString &peer)
{
    QList<qint64> ids;
    if (!db.transaction())
        return ids;
    QSqlQuery q(db);
    q.prepare("SELECT id FROM messages WHERE peer=? AND unread=1");
    q.addBindValue(peer);
    if (q.exec()) {
        while (q.next())
            ids.append(q.value(0).toLongLong());
        q.finish();
        q.prepare("INSERT OR IGNORE INTO receipts(id,kind,peer) SELECT id,1,peer FROM messages WHERE peer=? AND unread=1");
        q.addBindValue(peer);
        if (q.exec()) {
            q.prepare("UPDATE messages SET unread=0 WHERE peer=? AND unread=1");
            q.addBindValue(peer);
            if (q.exec() && db.commit())
                return ids;
        }
    }
    db.rollback();
    return {};
}

qint64 ChatCache::cursor() const
{
    QSqlQuery q(db);
    return q.exec("SELECT cursor FROM chat_sync WHERE id=1") && q.next() ? q.value(0).toLongLong() : 0;
}

QList<QJsonObject> ChatCache::receipts() const
{
    QSqlQuery q(db);
    QList<QJsonObject> result;
    if (q.exec("SELECT id,kind,peer FROM receipts ORDER BY id,kind")) {
        while (q.next())
            result.append({{"id",q.value(0).toString()},{"read",q.value(1).toBool()},{"peer",q.value(2).toString()}});
    }
    return result;
}

void ChatCache::confirm(qint64 id, bool read)
{
    QSqlQuery q(db);
    q.prepare("DELETE FROM receipts WHERE id=? AND kind=?");
    q.addBindValue(id);
    q.addBindValue(int(read));
    q.exec();
}
