#ifndef CLIENT_H
#define CLIENT_H

#include "protocol.h"
#include "reshandler.h"

#include <QTcpSocket>//通信的函数
#include <QWidget>

QT_BEGIN_NAMESPACE
namespace Ui { class Client; }
QT_END_NAMESPACE

class Client : public QWidget
{
    Q_OBJECT

public:

    ~Client();
    void loadconfig();//加载配置的函数
    QString m_strIP;//将IP定义为成员变量
    quint16 m_usPort;//将端口号定义为成员变量
    QString m_strLoginName;//登录名
    QString m_strRootPath;
    ResHandler* m_prh;
    QByteArray buffer;
    PDU* readMsg();
    void handleMsg(PDU* pdu);
    static Client& getinstance();//提供的对象获取方法
    QTcpSocket socket;//用于网络通信的对象
public slots:
    void sendMsg(PDU* pdu);
    void showConnect();//展示连接结果
    void recvMsg();
private slots:
    void on_regist_PB_clicked();

    void on_login_PB_clicked();

private:
    Ui::Client *ui;
    Client(QWidget *parent = nullptr);//构造函数私有化
    Client(const Client& instance)=delete;//拷贝构造无效化
    Client& operator=(const Client&)=delete;//拷贝赋值无效化
};
#endif // CLIENT_H
