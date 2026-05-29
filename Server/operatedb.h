#ifndef OPRERATEDB_H
#define OPRERATEDB_H

#include <QObject>
#include <QSqlDatabase>
class operateDB : public QObject
{
    Q_OBJECT
public:
    QSqlDatabase m_db;
    ~operateDB();
    void connect();
    static operateDB& getInstance();
    bool handleRegist(char* caName,char* caPwd);
    bool handleLogin(char *caName, char *caPwd);
    void handleOffline(const char* caName);
    int handleFind(const char* caName);
    QStringList handleOnlineUser();
    QStringList handleFlushFriend(const char* caName);
    int handleAddfriend(char *caCurName, char *caTarName);
    bool handleDelFriend(char *caCurName, char *caTarName);
    bool handleAddfriendAgree(char *caCurName, char *caTarName);

private:
    explicit operateDB(QObject *parent = nullptr);
    operateDB(const operateDB& instance)=delete;
    operateDB& operator=(const operateDB&)=delete;

signals:

};

#endif // OPRERATEDB_H
