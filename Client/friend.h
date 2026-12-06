#pragma once

#include "chat.h"
#include "onlineuser.h"
#include <QHash>
#include <QJsonArray>
#include <QWidget>

namespace Ui { class Friend; }
class QPushButton;

class Friend : public QWidget
{
    Q_OBJECT
public:
    explicit Friend(QWidget *parent = nullptr);
    ~Friend();
    OnlineUser *m_pOnlineuser;
    Chat *getChat() const;
    void updateState(const QJsonObject &state);
    void handleResult(const QJsonObject &result);
    void updateUnread();
    QStringList friendNames() const;
    QString activeEpoch(const QString &peer) const;
private slots:
    void on_find_PB_clicked();
    void on_onlineuser_PB_clicked();
    void on_flush_PB_clicked();
    void on_del_PB_clicked();
    void on_chat_PB_clicked();
private:
    void showRequests();
    Ui::Friend *ui;
    Chat *m_pChat;
    QPushButton *requestsButton;
    QHash<QString, QString> epochs;
    QJsonArray requests;
};
