# SimpleFTP

## 项目来源与协作说明

本项目是使用 Codex 在提示词驱动下生成并迭代完善的课程实验产物。相关提示词是基于参考 Java 工程和课程实验要求整理后，用于驱动 Codex 生成与增量修改本项目。开发时使用的主要提示词文件位于：

- [prompts/ftp_mingw_prompt.md](prompts/ftp_mingw_prompt.md)
- [prompts/ftp_register_update_prompt.md](prompts/ftp_register_update_prompt.md)

参考的 Java 工程仓库地址为：

- <https://github.com/X-Immortal/simple-http-program>

本项目与参考仓库的关系是“参考其工程拆分和分层组织方式”，但最终实现的是独立的 `C++17 + Winsock2` 简化 FTP 客户端/服务器项目。

人工与 Codex 分工如下：

- 人工负责：提出实验目标、限定技术栈与平台、提供增量修改要求、指定参考仓库、审阅阶段性结果并决定继续调整的方向。
- Codex 负责：根据提示词生成项目源码、补充注册功能、更新文档、调整构建配置、执行编译与联调测试、根据测试结果修复问题并清理无关产物。

因此，当前仓库可以视为“人工给出需求与验收约束，Codex 完成实现、调试和文档整理”的协作结果。

## 项目简介

`SimpleFTP` 是一个基于 `C++17 + Winsock2` 的 Windows 简化 FTP 课程实验项目，采用清晰的分层结构：`common` 负责 TCP 与文件工具，`server` 负责协议与业务处理，`client` 负责交互式命令行。

项目目录：

```text
SimpleFTP/
├── Doc/
│   ├── report.md
│   └── usage.md
├── Src/
│   ├── common/
│   │   ├── SocketUtil.h
│   │   ├── SocketUtil.cpp
│   │   ├── FileUtil.h
│   │   └── FileUtil.cpp
│   ├── server/
│   │   ├── FTPServer.h
│   │   ├── FTPServer.cpp
│   │   └── main.cpp
│   └── client/
│       ├── FTPClient.h
│       ├── FTPClient.cpp
│       └── main.cpp
├── bin/
├── CMakeLists.txt
└── README.md
```

## 功能

- 服务端监听指定端口并支持多客户端并发访问
- 用户登录认证，默认账户 `user / 123456`
- 支持 `REGISTER <username> <password>` 注册新用户并持久化到 `server_root/users.txt`
- 每个用户拥有独立工作目录，根目录限制在 `server_root/home/<username>`
- 支持 `REGISTER`、`USER`、`PASS`、`PWD`、`CWD`、`LIST`、`RETR`、`STOR`、`QUIT`
- 文件按二进制方式传输，上传/下载前通过 `SIZE <bytes>` 协议行发送长度
- 客户端下载目录默认为 `client_downloads`

## 编译

先创建输出目录：

```powershell
New-Item -ItemType Directory -Force bin
```

服务端：

```powershell
g++ -std=c++17 -Wall -Wextra -O2 -I Src/common Src/server/main.cpp Src/server/FTPServer.cpp Src/common/SocketUtil.cpp Src/common/FileUtil.cpp -lws2_32 -o bin/ftp_server.exe
```

客户端：

```powershell
g++ -std=c++17 -Wall -Wextra -O2 -I Src/common Src/client/main.cpp Src/client/FTPClient.cpp Src/common/SocketUtil.cpp Src/common/FileUtil.cpp -lws2_32 -o bin/ftp_client.exe
```

如果使用 CMake：

```powershell
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build
```

## 运行

启动服务端：

```powershell
bin\ftp_server.exe 2121
```

启动客户端：

```powershell
bin\ftp_client.exe 127.0.0.1 2121
```

其中 `<host>` 可以使用 IPv4 地址或主机名，例如 `localhost`。

示例命令：

```text
REGISTER alice Alice123
USER alice
PASS Alice123
PWD
LIST
QUIT

USER user
PASS 123456
PWD
LIST
STOR test.txt
RETR test.txt
QUIT
```

`REGISTER` 规则：

- 用户名只允许字母、数字、下划线、短横线
- 用户名长度 `3` 到 `32`
- 密码长度至少 `6`
- 注册成功返回 `200 Register success`
- 重复用户名返回 `409 User already exists`
- 非法用户名或密码返回 `400 Invalid username or password`

首次运行会自动创建：

- `server_root/`
- `server_root/users.txt`
- `server_root/home/<username>/`
- `client_downloads/`

更完整的使用说明见 [Doc/usage.md](Doc/usage.md)；课程实验报告见 [Doc/report.md](Doc/report.md)。
