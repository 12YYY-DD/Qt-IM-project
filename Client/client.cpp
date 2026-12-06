#include "client.h"
#include "index.h"
#include "ui_client.h"
#include "../filewire.h"
#include "../friendwire.h"
#include <QFile>
#include <QMessageBox>

Client::Client(QWidget *parent) : QWidget(parent), ui(new Ui::Client)
{
    ui->setupUi(this);
    QFile config(":/connect.config");
    if (config.open(QIODevice::ReadOnly | QIODevice::Text)) {
        const auto lines = QString::fromUtf8(config.readAll()).split('\n');
        host = lines.value(0).trimmed();
        port = lines.value(1).trimmed().toUShort();
    }
    retry.setSingleShot(true);
    retry.setInterval(2000);
    connect(&retry, &QTimer::timeout, this, &Client::reconnect);
    heartbeat.setInterval(10000);
    connect(&heartbeat, &QTimer::timeout, this, [this] {
        if (lastPacket.hasExpired(35000)) {
            socket.abort();
            return;
        }
        sendMsg(FriendWire::packet(FriendWire::Ping));
        if (authenticated()) {
            sendReceipts();
            sendPending();
        }
    });
    syncTimer.setSingleShot(true);
    connect(&syncTimer, &QTimer::timeout, this, &Client::sync);
    viewTimer.setSingleShot(true);
    viewTimer.setInterval(40);
    connect(&viewTimer, &QTimer::timeout, this, [] {
        auto *friends = Index::getinstance().getFriend();
        auto *chat = friends->getChat();
        if (chat->isVisible())
            chat->refresh(chat->isActiveWindow() && !chat->isMinimized());
        friends->updateUnread();
    });
    connect(&socket, &QTcpSocket::connected, this, &Client::onConnected);
    connect(&socket, &QTcpSocket::disconnected, this, &Client::disconnected);
    connect(&socket, &QTcpSocket::readyRead, this, &Client::receive);
    connect(&socket, &QTcpSocket::errorOccurred, this, [this] {
        if (socket.state() == QAbstractSocket::UnconnectedState && !retry.isActive())
            disconnected();
    });
    if (!host.isEmpty() && port)
        reconnect();
    else
        notice("服务端地址配置无效。");
}

Client::~Client() { delete ui; }

Client &Client::getinstance()
{
    static Client instance;
    return instance;
}

bool Client::authenticated() const
{
    return signedInNow && friendsReady && socket.state() == QAbstractSocket::ConnectedState;
}

void Client::setConnectionText(const QString &status)
{
    setWindowTitle(QString("Qt IM · %1").arg(status));
    if (!m_strLoginName.isEmpty())
        Index::getinstance().setWindowTitle(QString("账号：%1 · %2").arg(m_strLoginName, status));
}

void Client::notice(const QString &message)
{
    QWidget *parent = isVisible() ? static_cast<QWidget *>(this) : &Index::getinstance();
    auto *dialog = new QMessageBox(QMessageBox::Information, "提示", message, QMessageBox::Ok, parent);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
}

void Client::reconnect()
{
    if (socket.state() != QAbstractSocket::UnconnectedState)
        return;
    setConnectionText("正在连接");
    socket.connectToHost(host, port);
}

void Client::onConnected()
{
    lastPacket.start();
    heartbeat.start();
    setConnectionText("已连接");
    if (!m_strLoginName.isEmpty() && !loginPassword.isEmpty()) {
        setConnectionText("正在恢复登录");
        loginPending = true;
        sendCredentials(ENUM_MSG_TYPE_LOGIN_REQUEST, m_strLoginName, loginPassword);
    }
}

void Client::disconnected()
{
    buffer.clear();
    heartbeat.stop();
    syncTimer.stop();
    syncing = false;
    syncAgain = false;
    loginPending = false;
    friendsReady = false;
    if (signedInNow)
        Index::getinstance().getFile()->disconnected();
    signedInNow = false;
    setConnectionText("连接已断开，正在重试");
    if (!retry.isActive())
        retry.start();
}

void Client::sendMsg(PDU *packet)
{
    if (packet && socket.state() == QAbstractSocket::ConnectedState)
        socket.write(reinterpret_cast<char *>(packet), packet->uiTotalLen);
    free(packet);
}

void Client::receive()
{
    buffer.append(socket.readAll());
    while (buffer.size() >= qsizetype(sizeof(PDU))) {
        const auto *header = reinterpret_cast<const PDU *>(buffer.constData());
        if (header->uiTotalLen < sizeof(PDU) || header->uiTotalLen > 16 * 1024 * 1024 ||
            header->uiMsgLen != header->uiTotalLen - sizeof(PDU)) {
            socket.abort();
            return;
        }
        if (buffer.size() < header->uiTotalLen)
            return;
        QByteArray frame = buffer.left(header->uiTotalLen);
        buffer.remove(0, frame.size());
        lastPacket.restart();
        handleMsg(reinterpret_cast<const PDU *>(frame.constData()));
    }
}

void Client::handleMsg(const PDU *packet)
{
    if (packet->uiType == FriendWire::Pong)
        return;
    if (packet->uiType >= FileWire::Listing && packet->uiType <= FileWire::Error) {
        Index::getinstance().getFile()->handlePacket(packet);
        return;
    }
    switch (packet->uiType) {
    case FriendWire::State: {
        Index::getinstance().getFriend()->updateState(ChatWire::decode(packet));
        if (!friendsReady && signedInNow) {
            friendsReady = true;
            setConnectionText("在线");
            sendPending();
            sendReceipts();
            sync();
        }
        break;
    }
    case FriendWire::Result: {
        const auto result = ChatWire::decode(packet);
        Index::getinstance().getFriend()->handleResult(result);
        if (signedInNow && !friendsReady && result.value("operation").toInt() == FriendWire::List)
            socket.abort();
        break;
    }
    case ChatWire::Message:
    case ChatWire::NextPage:
    case ChatWire::SyncDone:
    case ChatWire::Receipt:
    case ChatWire::Error:
        handleChatPacket(packet);
        break;
    case ENUM_MSG_TYPE_REGIST_RESPOND:
        responses.regist(packet);
        break;
    case ENUM_MSG_TYPE_LOGIN_RESPOND:
        responses.login(packet);
        break;
    case ENUM_MSG_TYPE_ONLINEUSER_RESPOND:
        responses.onlineuser(packet);
        break;
    }
}

void Client::sendCredentials(unsigned type, const QString &name, const QString &password)
{
    auto *packet = mkPDU();
    const auto account = name.toUtf8();
    const auto secret = password.toUtf8();
    memcpy(packet->caData, account.constData(), account.size());
    memcpy(packet->caData + 32, secret.constData(), secret.size());
    packet->uiType = type;
    sendMsg(packet);
}

void Client::on_regist_PB_clicked()
{
    const auto name = ui->name_LE->text();
    const auto password = ui->pwd_LE->text();
    if (name.isEmpty() || password.isEmpty() || name.toUtf8().size() > 32 || password.toUtf8().size() > 32) {
        notice("用户名和密码各需在 1 到 32 个 UTF-8 字节以内。");
        return;
    }
    if (socket.state() != QAbstractSocket::ConnectedState) {
        notice("尚未连接服务端，请等待连接后再注册。");
        return;
    }
    sendCredentials(ENUM_MSG_TYPE_REGIST_REQUEST, name, password);
}

void Client::on_login_PB_clicked()
{
    const auto name = ui->name_LE->text();
    const auto password = ui->pwd_LE->text();
    if (name.isEmpty() || password.isEmpty() || name.toUtf8().size() > 32 || password.toUtf8().size() > 32) {
        notice("用户名和密码各需在 1 到 32 个 UTF-8 字节以内。");
        return;
    }
    if (socket.state() != QAbstractSocket::ConnectedState) {
        notice("尚未连接服务端，请等待连接后再登录。");
        return;
    }
    if (!loginPending) {
        loginPending = true;
        loginPassword = password;
        sendCredentials(ENUM_MSG_TYPE_LOGIN_REQUEST, name, password);
    }
}

void Client::signedIn(const QString &name)
{
    loginPending = false;
    const bool reopen = name != m_strLoginName || !signedInNow;
    m_strLoginName = name;
    if (reopen && !chatCache.open(host + ":" + QString::number(port), name)) {
        notice("无法打开本机消息缓存，请检查磁盘空间后重试。");
        loginFailed(false);
        socket.abort();
        return;
    }
    signedInNow = true;
    ui->pwd_LE->clear();
    setConnectionText("正在同步好友");
    Index::getinstance().show();
    hide();
    sendMsg(FriendWire::packet(FriendWire::List));
}

void Client::loginFailed(bool alreadyOnline)
{
    loginPending = false;
    if (alreadyOnline && !m_strLoginName.isEmpty()) {
        socket.abort();
        return;
    }
    if (!m_strLoginName.isEmpty()) {
        auto &index = Index::getinstance();
        index.getFriend()->updateState({});
        index.getFriend()->getChat()->clearDrafts();
        index.getFriend()->m_pOnlineuser->hide();
        index.hide();
    }
    m_strLoginName.clear();
    loginPassword.clear();
    show();
    setConnectionText("待登录");
    notice(alreadyOnline ? "此账号已有客户端在线。" : "登录未完成，请检查账号、密码和本机缓存。");
}

void Client::sendPending()
{
    for (auto draft : chatCache.pending()) {
        if (draft.contains("path")) {
            draft.insert("receiptOnly",true);
            sendMsg(FileWire::control(FileWire::Share, draft));
        } else {
            sendMsg(ChatWire::packet(ChatWire::Send, draft));
        }
    }
}

void Client::sendReceipts()
{
    if (!authenticated())
        return;
    for (const auto &receipt : chatCache.receipts())
        sendMsg(ChatWire::packet(receipt.value("read").toBool() ? ChatWire::Read : ChatWire::Received, receipt));
}

void Client::sync()
{
    if (authenticated() && !syncing) {
        syncing = true;
        sendMsg(ChatWire::packet(ChatWire::Sync, {{"after",QString::number(chatCache.cursor())}}));
    }
}

void Client::handleChatPacket(const PDU *packet)
{
    const auto row = ChatWire::decode(packet);
    if (packet->uiType == ChatWire::Receipt) {
        chatCache.confirm(row.value("id").toString().toLongLong(), row.value("read").toBool());
        return;
    }
    if (packet->uiType == ChatWire::NextPage || packet->uiType == ChatWire::SyncDone) {
        sendReceipts();
        syncing = false;
        if (packet->uiType == ChatWire::NextPage) {
            sync();
        } else if (syncAgain) {
            syncAgain = false;
            syncTimer.start(800);
        }
        return;
    }
    if (packet->uiType == ChatWire::Error) {
        const auto token = row.value("token").toString();
        if (!token.isEmpty()) {
            if (!row.value("retryable").toBool())
                chatCache.reject(token);
            if (!viewTimer.isActive())
                viewTimer.start();
        } else if (row.value("sync").toBool()) {
            syncing = false;
            syncTimer.start(3000);
        }
        notice(row.value("reason").toString());
        return;
    }
    if (!chatCache.save(row)) {
        notice("本机消息保存失败。请检查磁盘空间，连接恢复后会重新同步。");
        socket.abort();
        return;
    }
    auto *chat = Index::getinstance().getFriend()->getChat();
    if (chat->isVisible() && (chat->m_strChatName == row.value("from").toString() ||
                             chat->m_strChatName == row.value("to").toString()))
        chat->messageArrived();
    if (!row.value("sync").toBool()) {
        sendReceipts();
        if (syncing)
            syncAgain = true;
        else if (!syncTimer.isActive())
            syncTimer.start(800);
    }
    if (!viewTimer.isActive())
        viewTimer.start();
}
