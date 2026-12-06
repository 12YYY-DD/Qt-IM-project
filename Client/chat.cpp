#include "chat.h"
#include "ui_chat.h"
#include "client.h"
#include "index.h"
#include "../chatwire.h"
#include <QEvent>
#include <QLocale>
#include <QScrollBar>
#include <QTextCursor>
#include <QUrl>

Chat::Chat(QWidget *parent) : QWidget(parent), ui(new Ui::Chat)
{
    ui->setupUi(this);
    auto *older = new QPushButton("加载更早消息", this);
    ui->verticalLayout->insertWidget(0, older);
    connect(older, &QPushButton::clicked, this, [this] {
        historyLimit += 50;
        render(false, true);
    });
    ui->chatHistory_TB->setOpenLinks(false);
    connect(ui->chatHistory_TB, &QTextBrowser::anchorClicked, this, [this](const QUrl &url) {
        if (url.scheme() != "im-file")
            return;
        const auto id = url.path();
        for (const auto &row : Client::getinstance().chatCache.history(m_strChatName, historyLimit)) {
            if (row.value("id").toString() == id) {
                Index::getinstance().getFile()->downloadShared(id, row.value("fileName").toString());
                return;
            }
        }
    });
}

Chat::~Chat() { delete ui; }

void Chat::openPeer(const QString &peer)
{
    if (peer == m_strChatName)
        return;
    if (!m_strChatName.isEmpty())
        drafts.insert(m_strChatName, ui->message_LE->text());
    m_strChatName = peer;
    ui->message_LE->setText(drafts.value(peer));
    ui->chatHistory_TB->clear();
    historyLimit = 50;
    updateTitle();
}

void Chat::clearDrafts()
{
    drafts.clear();
    ui->message_LE->clear();
}

void Chat::updateTitle()
{
    const bool active = !Index::getinstance().getFriend()->activeEpoch(m_strChatName).isEmpty();
    setWindowTitle(QString("与 %1 聊天%2").arg(m_strChatName,
                   active ? QString() : QStringLiteral("（对方暂时不是你的好友）")));
}

void Chat::on_send_PB_clicked()
{
    if (m_strChatName.isEmpty())
        return;
    auto &client = Client::getinstance();
    const auto text = ui->message_LE->text().trimmed();
    if (text.isEmpty())
        return;
    const auto epoch = Index::getinstance().getFriend()->activeEpoch(m_strChatName);
    if (epoch.isEmpty()) {
        client.notice("对方暂时不是你的好友，消息未发送。");
        return;
    }
    if (text.toUtf8().size() > 128 * 1024) {
        client.notice("消息太长，请分成多条发送。");
        return;
    }
    const auto queued = client.chatCache.enqueue(m_strChatName, text, epoch);
    if (queued.isEmpty()) {
        client.notice("无法写入本机消息缓存。");
        return;
    }
    if (client.authenticated())
        client.sendMsg(ChatWire::packet(ChatWire::Send, queued));
    ui->message_LE->clear();
    refresh(false);
}

void Chat::messageArrived()
{
    const auto *bar = ui->chatHistory_TB->verticalScrollBar();
    if (bar->value() < bar->maximum())
        ++historyLimit;
}

void Chat::refresh(bool read) { render(read, false); }

void Chat::render(bool read, bool older)
{
    if (m_strChatName.isEmpty())
        return;
    auto &client = Client::getinstance();
    auto *history = ui->chatHistory_TB;
    auto *bar = history->verticalScrollBar();
    const int position = bar->value();
    const int oldMaximum = bar->maximum();
    history->clear();
    QTextCursor cursor(history->document());
    for (const auto &row : client.chatCache.history(m_strChatName, historyLimit)) {
        if (cursor.position())
            cursor.insertBlock();
        cursor.insertText(row.value("author").toString() + "：", QTextCharFormat());
        if (!row.contains("fileName")) {
            cursor.insertText(row.value("body").toString(), QTextCharFormat());
            continue;
        }
        const auto size = QLocale().formattedDataSize(row.value("fileSize").toString().toLongLong());
        cursor.insertText("文件 " + row.value("fileName").toString() + "（" + size + "） ", QTextCharFormat());
        QTextCharFormat link;
        link.setAnchor(true);
        link.setAnchorHref("im-file:" + row.value("id").toString());
        link.setForeground(palette().link());
        link.setFontUnderline(true);
        cursor.insertText("下载", link);
    }
    if (older)
        bar->setValue(position + bar->maximum() - oldMaximum);
    else
        bar->setValue(position >= oldMaximum ? bar->maximum() : position);
    if (read && !client.chatCache.markRead(m_strChatName).isEmpty()) {
        client.sendReceipts();
        Index::getinstance().getFriend()->updateUnread();
    }
}

void Chat::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::ActivationChange && isActiveWindow() && isVisible() && !isMinimized())
        refresh(true);
}
