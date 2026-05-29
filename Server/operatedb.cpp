#include "operatedb.h"
#include <QSqlError>
#include <QDebug>
#include <QSqlQuery>
#include <QDir>
#include "server.h"
operateDB::operateDB(QObject *parent) : QObject(parent)
{
    m_db=QSqlDatabase::addDatabase("QMYSQL");
}

operateDB::~operateDB()
{
    m_db.close();
}

void operateDB::connect()
{
    m_db.setHostName("localhost");
    m_db.setPort(3306);
    m_db.setUserName("root");
    m_db.setPassword("123456");
    m_db.setDatabaseName("project");
    if(m_db.open())
    {
        qDebug()<<"数据库连接成功";
    }
    else
    {
        qDebug()<<"数据库连接失败"<<Qt::endl<<m_db.lastError().text();
    }
}

operateDB &operateDB::getInstance()
{
    static operateDB instance;
    return instance;
}

bool operateDB::handleRegist(char *caName, char *caPwd)
{
    if(caName==NULL||caPwd==NULL)
    {
        return false;
    }
    QString sql = QString("select * from user_info where name ='%1'").arg(caName);
    qDebug()<<"查询用户是否存在";
    QSqlQuery q;
    if(!q.exec(sql))
    {
        return false;
    }
    if(q.next())
    {
        return false;
    }
    sql = QString("insert into user_info(name,pwd)values('%1','%2')").arg(caName).arg(caPwd);
    qDebug()<<"插入一个新用户"<<sql;
    return q.exec(sql);
}

bool operateDB::handleLogin(char *caName, char *caPwd)
{
    if(caName==NULL||caPwd==NULL)
    {
        return false;
    }
    QString sql = QString("select * from user_info where name ='%1' and pwd = '%2'").arg(caName).arg(caPwd);
    qDebug()<<"查询用户是否存在/密码是否正确"<<sql;
    QSqlQuery q;
    if(!q.exec(sql))
    {
        return false;
    }
    if(!q.next())
    {
        return false;
    }
    sql=QString("update user_info set online = 1 where name = '%1' and pwd = '%2'").arg(caName).arg(caPwd);
    qDebug()<<"online置为1"<<sql;
    return q.exec(sql);
}

void operateDB::handleOffline(const char *caName)
{
     QString sql = QString("update user_info set online = 0 where name = '%1'").arg(caName);
      qDebug()<<"online置为0"<<sql;
      QSqlQuery q;
      q.exec(sql);
}

int operateDB::handleFind(const char *caName)
{
    if(caName==NULL)
    {
        return -1;
    }
    QString sql = QString("select online from user_info where name = '%1'").arg(caName);
     qDebug()<<"查询用户online字段"<<sql;
     QSqlQuery q;
     q.exec(sql);
     if(q.next())
     {
         return q.value(0).toInt();
     }
     return 2;
}

QStringList operateDB::handleOnlineUser()
{
    QString sql=QString("select name from user_info where online =1");
    qDebug()<<"查询在线用户"<<sql;
    QSqlQuery q;
    q.exec(sql);
    QStringList result;
    result.clear();
    while(q.next())
    {
        result.append(q.value(0).toString());
    }
    return result;
}

QStringList operateDB::handleFlushFriend(const char *caName)
{
    QStringList result;
    if(caName==NULL)
    {
        return result;
    }
    result.append(QString(caName));
    QString sql = QString(R"(
        select u.name from user_info u
        where u.id in (
            select friend_id from friend
            where user_id=(select id from user_info where name='%1')
        )
        union
        select u.name from user_info u
        where u.id in (
            select user_id from friend
            where friend_id=(select id from user_info where name='%1')
        )
    )").arg(caName);
    QSqlQuery q;
    if(!q.exec(sql))
    {
        return result;
    }
    while(q.next())
    {
        QString name = q.value(0).toString();
        if(!result.contains(name))
        {
            result.append(name);
        }
    }
    return result;
}

int operateDB::handleAddfriend(char *caCurName, char *caTarName)
{
    if(caCurName==NULL||caTarName==NULL)
    {
        return -3;
    }
    if(QString(caCurName) == QString(caTarName))
    {
        return -2;
    }
    QString sql =QString(R"(select * from friend
                         where
                         (
                           user_id=(select id from user_info where name = '%1')
                           and
                           friend_id=(select id from user_info where name = '%2')
                         )
                         or
                         (
                           user_id=(select id from user_info where name = '%2')
                           and
                           friend_id=(select id from user_info where name = '%1')
                         );)").arg(caCurName).arg(caTarName);
    qDebug()<<"查询是否为好友"<<sql;
    QSqlQuery q;
    q.exec(sql);
    if(q.next())//是否是好友
    {
        return -2;
    }
    sql = QString("select online from user_info where name = '%1'").arg(caTarName);
    q.exec(sql);
    if(q.next())
    {
        return q.value(0).toInt();
    }
    return -1;
}

bool operateDB::handleDelFriend(char *caCurName, char *caTarName)
{
    if(caCurName==NULL||caTarName==NULL)
    {
        return false;
    }
    if(QString(caCurName) == QString(caTarName))
    {
        return false;
    }
    QString sql = QString(R"(
        select * from friend
        where
        (
            user_id=(select id from user_info where name = '%1')
            and
            friend_id=(select id from user_info where name = '%2')
        )
        or
        (
            user_id=(select id from user_info where name = '%2')
            and
            friend_id=(select id from user_info where name = '%1')
        )
    )").arg(caCurName).arg(caTarName);
    QSqlQuery q;
    if(!q.exec(sql) || !q.next())
    {
        return false;
    }
    sql = QString(R"(
        delete from friend
        where
        (
            user_id=(select id from user_info where name = '%1')
            and
            friend_id=(select id from user_info where name = '%2')
        )
        or
        (
            user_id=(select id from user_info where name = '%2')
            and
            friend_id=(select id from user_info where name = '%1')
        )
    )").arg(caCurName).arg(caTarName);
    if(!q.exec(sql))
    {
        return false;
    }
    return q.numRowsAffected() > 0;
}

bool operateDB::handleAddfriendAgree(char *caCurName, char *caTarName)
{
    if(caCurName==NULL||caTarName==NULL)
    {
        return false;
    }
    QString sql=QString(R"(insert into friend(user_id,friend_id)
            select u1.id,u2.id
            from user_info u1,user_info u2
            where u1.name='%1' and u2.name ='%2')").arg(caCurName).arg(caTarName);
    QSqlQuery q;
    return q.exec(sql);
}

