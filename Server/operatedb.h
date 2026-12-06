#pragma once

#include <QObject>
#include <QJsonObject>
#include <QSqlDatabase>

class operateDB : public QObject
{
    Q_OBJECT
public:
    static operateDB &getInstance();
    bool connect();
    bool initialize();
    bool handleRegist(const QString &name, const QString &password);
    bool handleLogin(const QString &name, const QString &password, QString &account);

    QJsonObject friendState(const QString &owner);
    QString findAccount(const QString &name);
    QString changeFriend(unsigned operation, const QString &owner, const QString &peer,
                         bool accept, const QString &requestId);
    bool canSend(const QString &owner, const QString &peer, const QString &epoch);
    bool canAccessConversation(const QString &owner, const QString &peer);
private:
    explicit operateDB(QObject *parent = nullptr);
    QSqlDatabase m_db;
};
