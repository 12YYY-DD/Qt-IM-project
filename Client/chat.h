#pragma once
#include <QHash>
#include <QWidget>

namespace Ui { class Chat; }

class Chat : public QWidget
{
    Q_OBJECT
public:
    explicit Chat(QWidget *parent = nullptr);
    ~Chat();
    QString m_strChatName;
    void openPeer(const QString &peer);
    void clearDrafts();
    void updateTitle();
    void refresh(bool markRead);
    void messageArrived();
protected:
    void changeEvent(QEvent *event) override;
private slots:
    void on_send_PB_clicked();
private:
    void render(bool markRead, bool older);
    Ui::Chat *ui;
    QHash<QString, QString> drafts;
    int historyLimit = 50;
};
