#include "operatedb.h"
#include "protocol.h"
#include "../friendwire.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

namespace {
constexpr int passwordIterations = 600000;

QByteArray passwordKey(const QString &password, const QByteArray &salt)
{
    return QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, password.toUtf8(),
                                               salt, passwordIterations, 32);
}

QByteArray passwordRecord(const QString &password)
{
    QByteArray salt;
    for (int i = 0; i < 4; ++i) {
        const auto random = QRandomGenerator::system()->generate();
        salt.append(reinterpret_cast<const char *>(&random), sizeof(random));
    }
    const auto key = passwordKey(password, salt);
    return key.size() == 32 ? salt.toHex() + ':' + key.toHex() : QByteArray();
}

bool matches(const QString &password, const QByteArray &record)
{
    if (record.size() != 97 || record.at(32) != ':')
        return false;
    const auto key = passwordKey(password, QByteArray::fromHex(record.left(32)));
    const auto stored = QByteArray::fromHex(record.mid(33));
    if (key.size() != 32 || stored.size() != 32)
        return false;
    unsigned difference = 0;
    for (qsizetype i = 0; i < key.size(); ++i)
        difference |= static_cast<unsigned char>(key.at(i) ^ stored.at(i));
    return difference == 0;
}

bool execute(QSqlQuery &q, const QString &sql, const QVariantList &values = {})
{
    if (q.prepare(sql)) {
        for (const auto &value : values)
            q.addBindValue(value);
        if (q.exec())
            return true;
    }
    qWarning() << "Account database operation failed:" << q.lastError().nativeErrorCode();
    return false;
}

const QString pairSql = QStringLiteral(
    "SELECT a.id,b.id,b.name,"
    "EXISTS(SELECT 1 FROM friend f WHERE (f.user_id=a.id AND f.friend_id=b.id)"
    " OR (f.user_id=b.id AND f.friend_id=a.id)),COALESCE(r.epoch,0),COALESCE(r.removed_by,0)"
    " FROM user_info a JOIN user_info b ON a.id<>b.id AND b.name=?"
    " LEFT JOIN im_friend_removals r ON r.low_id=LEAST(a.id,b.id) AND r.high_id=GREATEST(a.id,b.id)"
    " WHERE a.name=?");
}

operateDB::operateDB(QObject *parent) : QObject(parent), m_db(QSqlDatabase::addDatabase("QMYSQL")) {}

operateDB &operateDB::getInstance()
{
    static operateDB instance;
    return instance;
}

bool operateDB::connect()
{
    m_db.setHostName(qEnvironmentVariable("QT_IM_DB_HOST", "localhost"));
    m_db.setPort(3306);
    m_db.setUserName(qEnvironmentVariable("QT_IM_DB_USER", "root"));
    QString password = qEnvironmentVariable("QT_IM_DB_PASSWORD");
    if (!qEnvironmentVariableIsSet("QT_IM_DB_PASSWORD")) {
        QFile localPassword(QDir::home().filePath(".qt-im-db-password"));
        if (localPassword.open(QIODevice::ReadOnly | QIODevice::Text))
            password = QString::fromUtf8(localPassword.readLine());
        if (password.endsWith('\n'))
            password.chop(1);
    }
    m_db.setPassword(password);
    m_db.setDatabaseName(qEnvironmentVariable("QT_IM_DATABASE", "project"));
    if (!m_db.open()) {
        qCritical() << "数据库连接失败" << m_db.lastError().nativeErrorCode();
        return false;
    }
    qInfo() << "数据库连接成功";
    return true;
}

bool operateDB::initialize()
{
    QSqlQuery q;
    if (!q.exec("CREATE TABLE IF NOT EXISTS user_info (id INT AUTO_INCREMENT PRIMARY KEY,"
                "name VARCHAR(32) NOT NULL UNIQUE,pwd VARCHAR(32) NOT NULL,online BOOLEAN NOT NULL DEFAULT 0)"
                " ENGINE=InnoDB DEFAULT CHARSET=utf8mb4") ||
        !q.exec("CREATE TABLE IF NOT EXISTS friend (user_id INT NOT NULL,friend_id INT NOT NULL,"
                "PRIMARY KEY(user_id,friend_id)) ENGINE=InnoDB") ||
        !q.exec("CREATE TABLE IF NOT EXISTS im_friend_removals (low_id INT NOT NULL,high_id INT NOT NULL,"
                "epoch BIGINT NOT NULL,removed_by INT NULL,PRIMARY KEY(low_id,high_id)) ENGINE=InnoDB") ||
        !q.exec("CREATE TABLE IF NOT EXISTS im_friend_requests (sender INT NOT NULL,recipient INT NOT NULL,"
                "request_id CHAR(36) NOT NULL,status VARCHAR(10) NOT NULL,PRIMARY KEY(sender,recipient),"
                "KEY incoming(recipient,status)) ENGINE=InnoDB") ||
        !q.exec("SHOW COLUMNS FROM user_info LIKE 'pwd_hash'"))
        return false;
    const bool hasHash = q.next();
    q.finish();
    if (!hasHash && !q.exec("ALTER TABLE user_info ADD COLUMN pwd_hash VARBINARY(97) NULL"))
        return false;

    if (!m_db.transaction())
        return false;
    QSqlQuery update(m_db);
    bool ok = execute(q, "SELECT id,pwd FROM user_info WHERE pwd_hash IS NULL");
    while (ok && q.next()) {
        const auto record = passwordRecord(q.value(1).toString());
        ok = !record.isEmpty() && execute(update, "UPDATE user_info SET pwd_hash=?,pwd='' WHERE id=?",
                                         {record, q.value(0)});
    }
    q.finish();
    if (ok && m_db.commit())
        return true;
    m_db.rollback();
    return false;
}

bool operateDB::handleRegist(const QString &name, const QString &password)
{
    if (!findAccount(name).isEmpty())
        return false;
    const auto record = passwordRecord(password);
    QSqlQuery q;
    return !record.isEmpty() && execute(q, "INSERT INTO user_info(name,pwd,pwd_hash) VALUES (?,'',?)",
                                        {name, record});
}

bool operateDB::handleLogin(const QString &name, const QString &password, QString &account)
{
    QSqlQuery q;
    if (!execute(q, "SELECT name,pwd_hash FROM user_info WHERE name=?", {name}) ||
        !q.next() || !matches(password, q.value(1).toByteArray()))
        return false;
    account = q.value(0).toString();
    return true;
}

QString operateDB::findAccount(const QString &name)
{
    QSqlQuery q;
    return execute(q, "SELECT name FROM user_info WHERE name=?", {name}) && q.next()
            ? q.value(0).toString() : QString();
}

QJsonObject operateDB::friendState(const QString &owner)
{
    QSqlQuery q;
    QJsonArray contacts;
    const QString sql =
        "SELECT DISTINCT b.name,1,COALESCE(r.epoch,0) FROM user_info a"
        " JOIN friend f ON f.user_id=a.id OR f.friend_id=a.id"
        " JOIN user_info b ON b.id=IF(f.user_id=a.id,f.friend_id,f.user_id) AND b.id<>a.id"
        " LEFT JOIN im_friend_removals r ON r.low_id=LEAST(a.id,b.id) AND r.high_id=GREATEST(a.id,b.id)"
        " WHERE a.name=?"
        " UNION ALL SELECT b.name,0,r.epoch FROM user_info a"
        " JOIN im_friend_removals r ON (r.low_id=a.id OR r.high_id=a.id) AND r.removed_by<>a.id"
        " JOIN user_info b ON b.id=IF(r.low_id=a.id,r.high_id,r.low_id)"
        " WHERE a.name=? ORDER BY 1";
    if (!execute(q, sql, {owner, owner}))
        return {};
    while (q.next()) {
        contacts.append(QJsonObject{{"peer",q.value(0).toString()}, {"active",q.value(1).toBool()},
                                    {"epoch",q.value(2).toString()}});
    }
    QJsonArray requests;
    if (!execute(q, "SELECT s.name,r.name,f.request_id,f.status FROM im_friend_requests f "
                    "JOIN user_info s ON s.id=f.sender JOIN user_info r ON r.id=f.recipient "
                    "WHERE s.name=? OR (r.name=? AND f.status='pending') ORDER BY s.name,r.name", {owner,owner}))
        return {};
    while (q.next())
        requests.append(QJsonObject{{"from",q.value(0).toString()}, {"to",q.value(1).toString()},
                                    {"id",q.value(2).toString()}, {"status",q.value(3).toString()}});
    return {{"contacts",contacts},{"requests",requests}};
}

QString operateDB::changeFriend(unsigned operation, const QString &owner, const QString &peer,
                               bool accept, const QString &requestId)
{
    QSqlQuery q;
    const QString failure = QStringLiteral("好友操作未保存，请重试");
    if (!execute(q, pairSql, {peer, owner}))
        return failure;
    if (!q.next())
        return QStringLiteral("请选择其他有效账号");
    const int me = q.value(0).toInt();
    const int other = q.value(1).toInt();
    const bool friends = q.value(3).toBool();
    const int low = qMin(me, other);
    const int high = qMax(me, other);
    q.finish();

    if (operation == FriendWire::Apply) {
        if (friends)
            return QStringLiteral("对方已经是你的好友");
        const auto token = QUuid::createUuid().toString(QUuid::WithoutBraces);
        return execute(q, "INSERT INTO im_friend_requests(sender,recipient,request_id,status) VALUES(?,?,?,'pending')"
                          " ON DUPLICATE KEY UPDATE request_id=IF(status='pending',request_id,?),status='pending'",
                       {me,other,token,token}) ? QString() : failure;
    }

    if (operation == FriendWire::Remove && !friends)
        return QStringLiteral("对方暂时不是你的好友");
    if (!m_db.transaction())
        return failure;
    bool ok;
    if (operation == FriendWire::Remove) {
        ok = execute(q, "DELETE FROM friend WHERE (user_id=? AND friend_id=?) OR (user_id=? AND friend_id=?)",
                     {me,other,other,me}) && q.numRowsAffected() > 0
             && execute(q, "INSERT INTO im_friend_removals(low_id,high_id,epoch,removed_by) VALUES(?,?,1,?) "
                           "ON DUPLICATE KEY UPDATE epoch=epoch+1,removed_by=?", {low,high,me,me});
    } else {
        ok = execute(q, "UPDATE im_friend_requests SET status=? WHERE sender=? AND recipient=? "
                        "AND request_id=? AND status='pending'",
                     {accept ? "accepted" : "rejected",other,me,requestId}) && q.numRowsAffected() == 1;
        if (ok && accept) {
            ok = (friends || execute(q, "INSERT INTO friend(user_id,friend_id) VALUES(?,?)", {low,high}))
                 && execute(q, "UPDATE im_friend_removals SET removed_by=NULL WHERE low_id=? AND high_id=?", {low,high})
                 && execute(q, "UPDATE im_friend_requests SET status='accepted' WHERE sender=? AND recipient=? "
                               "AND status='pending'", {me,other});
        }
    }
    if (ok && m_db.commit())
        return {};
    m_db.rollback();
    return failure;
}

bool operateDB::canSend(const QString &owner, const QString &peer, const QString &epoch)
{
    QSqlQuery q;
    return execute(q, pairSql, {peer,owner}) && q.next() && q.value(3).toBool()
           && q.value(4).toString() == (epoch.isEmpty() ? QStringLiteral("0") : epoch);
}

bool operateDB::canAccessConversation(const QString &owner, const QString &peer)
{
    QSqlQuery q;
    return execute(q, pairSql, {peer,owner}) && q.next() &&
           (q.value(3).toBool() || (q.value(5).toInt() != 0 && q.value(5).toInt() != q.value(0).toInt()));
}
