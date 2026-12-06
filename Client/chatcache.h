#pragma once
#include <QJsonObject>
#include <QList>
#include <QSqlDatabase>
#include <QStringList>

class ChatCache
{
public:
    bool open(const QString &server, const QString &account);
    bool save(const QJsonObject &message);
    QJsonObject enqueue(const QString &peer, const QString &body, const QString &epoch, const QString &filePath = {});
    QList<QJsonObject> pending() const;
    void reject(const QString &token);
    QList<QJsonObject> history(const QString &peer, int limit) const;
    int unread(const QString &peer) const;
    QList<qint64> markRead(const QString &peer);
    qint64 cursor() const;
    QList<QJsonObject> receipts() const;
    void confirm(qint64 id, bool read);
private:
    QSqlDatabase db;
    QString owner;
};
