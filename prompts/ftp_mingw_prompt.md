# Windows MinGW 简化 FTP 项目生成提示词

```text
我有一个现有 Java 项目，它虽然叫 simple-http-program，但核心业务其实是基于 Socket 实现客户端/服务器文件服务：客户端 CLI、服务端监听、登录、目录访问、文件上传/下载、用户目录隔离、TCP 层和协议层分离。

现在请你参考这个项目的“工程结构和分层思想”，用 C++17 在 Windows 平台实现一个课程实验要求的简化 FTP 客户端和服务器端项目。

重要说明：
1. 只能参考原 Java 项目的架构设计，不要照搬 HTTP 协议。
2. 不要实现 GET/POST、HTTP Header、HTTP 状态码。
3. 新项目必须是 FTP 风格的客户端/服务器文件传输程序。
4. 必须基于 Windows 底层 Socket API 实现，即使用 Winsock2：
   - 使用 winsock2.h、ws2tcpip.h；
   - 链接 ws2_32；
   - 不允许使用 Boost.Asio、Qt Network、libcurl、MFC、Java Socket 等高层封装库。
5. 使用 C++17。
6. 编译环境使用 Windows + MinGW g++。
7. 不需要帮我制作压缩包，只需要生成项目源码、文档和编译运行说明。

实验基本要求：
实现一个 FTP 协议的客户端和服务器端，完成基本的文件传输功能。

请实现以下功能：

1. FTPServer：
   - 监听指定端口；
   - 接受客户端连接；
   - 支持多个客户端同时访问，可以使用 std::thread；
   - 维护每个客户端的当前工作目录；
   - 限制客户端只能访问服务器指定根目录，防止使用 ../ 进行路径穿越；
   - 支持基本用户登录认证；
   - 服务端根目录可以设置为 server_root；
   - 首次运行时如果 server_root 不存在，应自动创建。

2. FTPClient：
   - 提供交互式命令行界面；
   - 用户可以输入 FTP 命令；
   - 能连接服务器、登录、查看文件列表、切换目录、上传文件、下载文件、退出；
   - 下载文件默认保存到 client_downloads 目录；
   - 首次运行时如果 client_downloads 不存在，应自动创建。

3. FTP 命令至少支持：
   - USER <username>：输入用户名；
   - PASS <password>：输入密码；
   - PWD：显示当前远程目录；
   - CWD <path>：切换远程目录；
   - LIST：获取当前目录文件列表；
   - RETR <filename>：从服务器下载文件；
   - STOR <local_file> [remote_filename]：上传本地文件到服务器；
   - QUIT：退出连接。

4. FTP 响应使用类似 FTP 的三位数字状态码，例如：
   - 220 Service ready
   - 331 User name okay, need password
   - 230 User logged in
   - 530 Not logged in
   - 550 File unavailable
   - 150 Opening data transfer
   - 226 Transfer complete
   - 221 Goodbye
   - 500 Unknown command

5. 文件传输要求：
   - 文件内容必须按二进制方式传输；
   - 支持文本文件和图片等二进制文件；
   - 下载前可以先通过 LIST 获取服务器文件列表；
   - 上传和下载后要有明确成功/失败提示；
   - 传输文件前必须先发送文件大小；
   - 接收端必须根据文件大小循环 recv，不能只 recv 一次；
   - 发送端必须循环 send，确保完整发送。

实现方式要求：
为了课程实验可控，可以实现“简化 FTP”：
- 控制命令和文件数据使用同一个 TCP 连接传输；
- 但协议设计必须清楚区分命令、响应、文件长度和文件内容；
- 建议命令和响应使用一行文本，以 \r\n 结尾；
- 文件传输时先发送响应码和文件大小，再发送二进制文件内容。

请按类似下面的项目结构生成完整代码：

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
└── README.md

代码要求：
1. TCP Socket 收发封装成独立模块 SocketUtil。
2. FTP 命令解析和业务处理放在 FTPServer / FTPClient 中。
3. 文件读写、路径规范化、目录列表封装成 FileUtil。
4. 服务端和客户端分别有 main.cpp。
5. 服务端与客户端都要正确调用 WSAStartup 和 WSACleanup。
6. 服务端每个客户端连接使用独立线程处理。
7. 所有 socket 发送和接收都要处理部分发送、部分接收的问题。
8. 路径处理要防止访问 server_root 之外的文件。
9. 代码中添加必要注释，但不要过度注释。
10. 不要依赖第三方库。

MinGW 编译要求：
请提供 Windows PowerShell 或 CMD 下可直接执行的 MinGW g++ 编译命令，例如：

g++ -std=c++17 -Wall -Wextra -O2 -I Src/common Src/server/main.cpp Src/server/FTPServer.cpp Src/common/SocketUtil.cpp Src/common/FileUtil.cpp -lws2_32 -o bin/ftp_server.exe

g++ -std=c++17 -Wall -Wextra -O2 -I Src/common Src/client/main.cpp Src/client/FTPClient.cpp Src/common/SocketUtil.cpp Src/common/FileUtil.cpp -lws2_32 -o bin/ftp_client.exe

如果需要，也可以额外提供一个 Windows 可用的 Makefile，但必须保证上面的直接 g++ 编译命令可用。

运行示例要求：
请给出完整运行示例，包括：
1. 启动服务端：
   bin\ftp_server.exe 2121
2. 启动客户端：
   bin\ftp_client.exe 127.0.0.1 2121
3. 登录：
   USER user
   PASS 123456
4. 查看目录：
   PWD
   LIST
5. 上传文件：
   STOR test.txt
6. 下载文件：
   RETR test.txt
7. 退出：
   QUIT

实验报告要求：
请在 Doc/report.md 中生成课程实验报告，至少包括：
1. 实验目的；
2. 实验环境，明确写 Windows + MinGW + C++17 + Winsock2；
3. 总体设计；
4. 程序流程图，用 Mermaid 表示；
5. 主要模块说明；
6. 主要接口调用关系；
7. FTP 命令和响应码设计；
8. 文件上传流程；
9. 文件下载流程；
10. 多客户端并发处理说明；
11. 路径安全和用户目录隔离说明；
12. 测试过程和结果；
13. 遇到的问题和解决方法；
14. 总结。

提交内容要求：
最终项目应整理成三个文件夹：
- Doc：实验报告、使用说明；
- Src：全部源代码；
- bin：编译生成的可执行程序，或者保留空目录并在 README 中说明如何编译生成。

不需要制作压缩包。
不需要生成 Linux 版本。
不需要使用真正 FTP 的双连接 PASV/PORT 模式，本实验可以使用单连接简化实现，但文档中必须说明这是“简化 FTP 协议”。

请直接生成完整项目代码和文档，不要只给思路。
```
