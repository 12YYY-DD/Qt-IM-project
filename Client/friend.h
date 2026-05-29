#ifndef FRIEND_H
#define FRIEND_H

#include "chat.h"
#include "onlineuser.h"

#include <QWidget>
#include <QStringList>

namespace Ui {
class Friend;
}

class Friend : public QWidget
{
    Q_OBJECT

public:
    explicit Friend(QWidget *parent = nullptr);
    ~Friend();
    OnlineUser* m_pOnlineuser;
    Chat* m_pChat;
    void updateFriendList(const QStringList &nameList);
    Chat* getChat();
private slots:
    void on_find_PB_clicked();

    void on_onlineuser_PB_clicked();

    void on_flush_PB_clicked();

    void on_del_PB_clicked();

    void on_chat_PB_clicked();

private:
    Ui::Friend *ui;
};

#endif // FRIEND_H
