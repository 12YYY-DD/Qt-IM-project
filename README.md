# QtProject — CMake build (Qt6)

说明：将原 qmake 项目转换为 CMake（Qt6）。下面是 Windows + MinGW 的最小构建步骤。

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
