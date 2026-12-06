#include "client.h"
#include "friend.h"
#include "ui_friend.h"
#include "../friendwire.h"

#include <QInputDialog>
#include <QMessageBox>

namespace {
void request(FriendWire::Type type, const QJsonObject &data = {})
{
    auto &client = Client::getinstance();
    if (!client.authenticated()) {
        client.notice("目前已断线，请等待重新连接。");
        return;
    }
    client.sendMsg(FriendWire::packet(type, data));
}
}

Friend::Friend(QWidget *parent) : QWidget(parent), ui(new Ui::Friend),
    m_pOnlineuser(new OnlineUser), m_pChat(new Chat), requestsButton(new QPushButton("好友申请", this))
{
    ui->setupUi(this);
    ui->verticalLayout->insertWidget(4, requestsButton);
    connect(requestsButton, &QPushButton::clicked, this, &Friend::showRequests);
    connect(ui->listWidget, &QListWidget::itemDoubleClicked, this, &Friend::on_chat_PB_clicked);
}

Friend::~Friend()
{
    delete ui;
    delete m_pOnlineuser;
    delete m_pChat;
}

Chat *Friend::getChat() const { return m_pChat; }

void Friend::updateState(const QJsonObject &state)
{
    const QSignalBlocker updating(ui->listWidget);
    const auto *current = ui->listWidget->currentItem();
    const QString selected = current ? current->data(Qt::UserRole).toString() : QString();
    epochs.clear();
    ui->listWidget->clear();
    bool openContactVisible = false;
    for (const auto &value : state.value("contacts").toArray()) {
        const auto row = value.toObject();
        const auto peer = row.value("peer").toString();
        if (row.value("active").toBool())
            epochs.insert(peer, row.value("epoch").toString());
        auto *item = new QListWidgetItem(peer, ui->listWidget);
        item->setData(Qt::UserRole, peer);
        if (peer == selected)
            ui->listWidget->setCurrentItem(item);
        if (peer == m_pChat->m_strChatName)
            openContactVisible = true;
    }
    if (!openContactVisible && !m_pChat->m_strChatName.isEmpty()) {
        m_pChat->hide();
        m_pChat->openPeer({});
    } else if (openContactVisible) {
        m_pChat->updateTitle();
    }

    requests = state.value("requests").toArray();
    int incoming = 0;
    for (const auto &value : requests)
        if (value.toObject().value("to").toString() == Client::getinstance().m_strLoginName)
            ++incoming;
    requestsButton->setText(incoming ? QString("好友申请（%1）").arg(incoming) : QStringLiteral("好友申请"));
    updateUnread();
}

void Friend::updateUnread()
{
    for (int i = 0; i < ui->listWidget->count(); ++i) {
        auto *item = ui->listWidget->item(i);
        const auto peer = item->data(Qt::UserRole).toString();
        QString label = peer;
        if (!epochs.contains(peer))
            label += QStringLiteral("（对方已解除好友关系）");
        const int unread = Client::getinstance().chatCache.unread(peer);
        if (unread)
            label += QString("（%1 条未读）").arg(unread);
        item->setText(label);
    }
}

QStringList Friend::friendNames() const
{
    auto names = epochs.keys();
    names.sort();
    return names;
}

QString Friend::activeEpoch(const QString &peer) const { return epochs.value(peer); }

void Friend::on_find_PB_clicked()
{
    const auto peer = QInputDialog::getText(this, "查找用户", "用户名").trimmed();
    if (!peer.isEmpty())
        request(FriendWire::Search, {{"peer",peer}});
}

void Friend::handleResult(const QJsonObject &result)
{
    auto &client = Client::getinstance();
    const auto error = result.value("error").toString();
    if (!error.isEmpty()) {
        client.notice(error);
        return;
    }
    if (result.value("search").toBool()) {
        const auto peer = result.value("peer").toString();
        if (peer.isEmpty()) {
            client.notice("该用户不存在。");
            return;
        }
        const QString presence = result.value("online").toBool() ? QStringLiteral("在线") : QStringLiteral("离线");
        if (peer == client.m_strLoginName || epochs.contains(peer)) {
            client.notice(QString("%1 当前%2").arg(peer,presence));
            return;
        }
        auto *dialog = new QMessageBox(QMessageBox::Question, "添加好友",
            QString("%1 当前%2。发送好友申请吗？").arg(peer,presence), QMessageBox::Yes | QMessageBox::No, this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        connect(dialog, &QMessageBox::finished, this, [peer](int answer) {
            if (answer == QMessageBox::Yes)
                request(FriendWire::Apply, {{"peer",peer}});
        });
        dialog->open();
    } else if (result.value("operation").toInt() == FriendWire::Apply) {
        client.notice("好友申请已提交。可在好友申请查看处理结果。");
    }
}

void Friend::showRequests()
{
    const auto owner = Client::getinstance().m_strLoginName;
    QList<QJsonObject> rows;
    auto *dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle("好友申请");
    auto *layout = new QVBoxLayout(dialog);
    auto *list = new QListWidget(dialog);
    layout->addWidget(list);
    for (const auto &value : requests) {
        const auto row = value.toObject();
        const bool incoming = row.value("to").toString() == owner;
        const auto status = row.value("status").toString();
        const auto label = status == "pending" ? QStringLiteral("待处理")
                         : status == "accepted" ? QStringLiteral("已同意") : QStringLiteral("已拒绝");
        list->addItem(incoming ? QString("来自 %1 的申请").arg(row.value("from").toString())
                               : QString("发给 %1 的申请 · %2").arg(row.value("to").toString(),label));
        rows.append(row);
    }
    if (rows.isEmpty())
        list->addItem("暂无好友申请");
    auto *buttons = new QHBoxLayout;
    auto *accept = new QPushButton("同意", dialog);
    auto *reject = new QPushButton("拒绝", dialog);
    auto *close = new QPushButton("关闭", dialog);
    buttons->addWidget(accept);
    buttons->addWidget(reject);
    buttons->addWidget(close);
    layout->addLayout(buttons);
    accept->setEnabled(false);
    reject->setEnabled(false);
    connect(list, &QListWidget::currentRowChanged, dialog, [rows, owner, accept, reject](int index) {
        const bool incoming = index >= 0 && index < rows.size() && rows[index].value("to").toString() == owner;
        accept->setEnabled(incoming);
        reject->setEnabled(incoming);
    });
    const auto decide = [list, rows, dialog](bool accepted) {
        const auto row = rows.value(list->currentRow());
        if (!row.isEmpty()) {
            request(FriendWire::Decide, {{"peer",row.value("from")},{"id",row.value("id")},{"accept",accepted}});
            dialog->close();
        }
    };
    connect(accept, &QPushButton::clicked, dialog, [decide] { decide(true); });
    connect(reject, &QPushButton::clicked, dialog, [decide] { decide(false); });
    connect(close, &QPushButton::clicked, dialog, &QDialog::close);
    dialog->resize(400, 260);
    dialog->open();
}

void Friend::on_onlineuser_PB_clicked()
{
    auto &client = Client::getinstance();
    if (!client.authenticated()) {
        client.notice("目前已断线，请等待重新连接。");
        return;
    }
    m_pOnlineuser->show();
    auto *packet = mkPDU();
    packet->uiType = ENUM_MSG_TYPE_ONLINEUSER_REQUEST;
    client.sendMsg(packet);
}

void Friend::on_flush_PB_clicked()
{
    request(FriendWire::List);
}

void Friend::on_del_PB_clicked()
{
    const auto *item = ui->listWidget->currentItem();
    if (!item)
        return;
    const auto peer = item->data(Qt::UserRole).toString();
    if (!epochs.contains(peer)) {
        Client::getinstance().notice("对方暂时不是你的好友。");
        return;
    }
    if (QMessageBox::question(this, "删除好友", QString("确定删除 %1 吗？重新成为好友后可查看此前的聊天记录。").arg(peer))
        == QMessageBox::Yes)
        request(FriendWire::Remove, {{"peer",peer}});
}

void Friend::on_chat_PB_clicked()
{
    const auto *item = ui->listWidget->currentItem();
    if (!item)
        return;
    m_pChat->openPeer(item->data(Qt::UserRole).toString());
    m_pChat->showNormal();
    m_pChat->raise();
    m_pChat->activateWindow();
    m_pChat->refresh(true);
}
