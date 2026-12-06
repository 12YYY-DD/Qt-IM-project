# QtProject — CMake build (Qt6)

说明：将原 qmake 项目转换为 CMake（Qt6）。下面是 Windows + MinGW 的最小构建步骤。

开发协作、当前任务和验收记录见 [项目工作流](WORKFLOW.md)。

学习项目原理和准备复试可读[项目学习指南](项目学习指南.md)。模块关系、里程碑、验收范围与续作摘要见[项目架构与进度](项目架构与进度.md)。

## 本机日常启动

1. 双击桌面的 **Qt IM 服务端**，或双击项目根目录的 [启动服务端.cmd](启动服务端.cmd)。窗口显示监听成功和 MySQL 连接状态后即可使用，关闭该窗口会停止服务。
2. 双击桌面的 **Qt IM 客户端** 进入登录窗口。程序位于 `dist/Client/Client.exe`，请保留同目录下的 DLL 与插件。

服务端发布文件位于 `dist/Server`。两个发布目录均位于项目根目录下两层，启动时各自使用自己的目录作为工作目录，使 `../../user` 指向原有用户文件夹。

服务端通过 `QT_IM_DB_HOST`、`QT_IM_DB_USER`、`QT_IM_DATABASE` 和 `QT_IM_DB_PASSWORD` 读取数据库配置。口令也可以只在当前 Windows 用户目录下的 `.qt-im-db-password` 文件中保存一行，环境变量优先。

## 离线文字聊天

登录后，好友列表显示各好友的未读数。双击好友或选中后点“聊天”打开对应记录。发送方看到“已发送”时，服务端已经保存消息，对方可稍后登录接收。以前版本丢失的消息无法补回。

服务端首次启动时会在已创建的业务数据库中补齐账号、好友和消息表，并将旧账号密码迁移为带独立盐的 PBKDF2-SHA256 散列，账号原密码仍可用于登录。客户端使用 Qt SQLite 插件，Windows 发布目录需包含 `Qt6Sql.dll` 和 `sqldrivers/qsqlite.dll`。本机聊天缓存存放在 `%LOCALAPPDATA%/Client/chats/`，各账号独立保存。客户端和服务端应一起更新。

## 好友申请与删除

在“查找用户”中可以给离线用户发送好友申请。在“好友申请”中处理收到的申请或查看发出的申请状态。每个账号同时允许一个客户端登录。

主动删除好友后，自己的通讯录入口和聊天窗口会关闭。对方的通讯录保留原会话并标出好友关系已解除。删除前服务端已保存的消息仍会送达。关系解除期间，发送会失败。重新成为好友后，可以查看删除前的记录并发送新消息。

连接中断时，文字消息会保存到本机待发队列。客户端会尝试重连，登录恢复后补收消息并重试待发任务。换到另一个会话时，当前草稿会留在原会话。

## 文件上传、下载与分享

打开“文件”页，点击“上传文件”并选择本机文件。遇到同名文件时可以改名或取消。选中文件后可以下载到本机，或选择一位好友分享。好友登录后会在好友列表看到未读提示，在聊天记录里点击“下载”即可另存文件。

分享会保留服务端受理时的文件版本。发送方需要已连接服务端，对方可以离线。默认配置下，个人文件位于 `user/`，分享副本位于 `user.transfers/shared/`。迁移或备份时应保留这两个目录和 MySQL 数据库。服务端启动时自动建立 `im_file_shares` 表，和客户端一起更新后即可使用。

## 构建步骤

```bash
mkdir build
cd build
cmake -G "MinGW Makefiles" -DCMAKE_PREFIX_PATH="D:/QT/6.9.3/mingw_64" ..
cmake --build . --config Debug
```

注意：请把 `-DCMAKE_PREFIX_PATH` 替换为你的 Qt6 安装路径。

## 构建成果

- `build/Client/Client.exe` — 客户端应用
- `build/Server/Server.exe` — 服务器应用

## 代码修复

完成 CMake 转换时修复以下 Qt6 兼容性问题：

1. **Server 组件依赖**：`server.h` 继承 `QWidget`，故在 `Server/CMakeLists.txt` 中添加了 `Qt6::Widgets` 和 `Qt6::Gui`。
2. **endl 声明**：
   - `operatedb.cpp:30` — 改用 `Qt::endl` 
   - `server.cpp:32` — 改用 `Qt::endl`

## 文件删除

已删除的 qmake 相关文件：
- `Client/Client.pro`
- `Client/Client.pro.user`
- `Server/Server.pro`
- `Server/Server.pro.user`
- `build-Client-Desktop_Qt_5_14_2_MinGW_64_bit-Debug/` 目录
- `build-Server-Desktop_Qt_5_14_2_MinGW_64_bit-Debug/` 目录

所有源代码、UI 文件（.ui）和资源文件（.qrc）已保留。
