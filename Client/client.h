#pragma once

#include "protocol.h"
#include "reshandler.h"
#include "chatcache.h"
#include <QElapsedTimer>
#include <QTimer>
#include <QTcpSocket>
#include <QWidget>

namespace Ui { class Client; }

class Client : public QWidget
{
    Q_OBJECT
public:
    ~Client();
    static Client &getinstance();
    QString m_strLoginName;
    ChatCache chatCache;
    QTcpSocket socket;

    bool authenticated() const;
    void sendMsg(PDU *packet);
    void notice(const QString &message);
    void signedIn(const QString &name);
    void loginFailed(bool alreadyOnline);
    void sendReceipts();
private slots:
    void on_regist_PB_clicked();
    void on_login_PB_clicked();
private:
    explicit Client(QWidget *parent = nullptr);
    void reconnect();
    void disconnected();
    void onConnected();
    void receive();
    void handleMsg(const PDU *packet);
    void handleChatPacket(const PDU *packet);
    void sendCredentials(unsigned type, const QString &name, const QString &password);
    void sendPending();
    void sync();
    void setConnectionText(const QString &status);

    Ui::Client *ui;
    ResHandler responses;
    QString host;
    quint16 port = 0;
    QString loginPassword;
    QByteArray buffer;
    QTimer retry;
    QTimer heartbeat;
    QTimer syncTimer;
    QTimer viewTimer;
    QElapsedTimer lastPacket;
    bool signedInNow = false;
    bool friendsReady = false;
    bool syncing = false;
    bool syncAgain = false;
    bool loginPending = false;
};
