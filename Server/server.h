#ifndef SERVER_H
#define SERVER_H

#include <QWidget>

class Server : public QWidget
{
    Q_OBJECT
public:

    ~Server();
    void loadconfig();
    QString m_strIP;
    quint16 m_usPort;
    QString m_strRootPath;
    static Server& getinstance();
private:
    Server(QWidget *parent = nullptr);
    Server(const Server& instance)=delete;//拷贝构造无效化
    Server& operator=(const Server&)=delete;//拷贝赋值无效化
};
#endif // WIDGET_H
