# 简化 FTP 课程实验报告

## 1. 实验目的

1. 掌握基于 TCP Socket 的客户端/服务器程序设计方法。
2. 理解 FTP 风格控制命令和文件传输流程。
3. 学习在 Windows 平台使用 `Winsock2` 完成网络通信。
4. 实现多客户端并发访问、用户认证、目录访问控制和二进制文件传输。

## 2. 实验环境

- 操作系统：Windows
- 编译器：MinGW g++
- 语言标准：C++17
- 网络库：Winsock2（`winsock2.h`、`ws2tcpip.h`、链接 `ws2_32`）

## 3. 总体设计

本项目采用分层结构设计：

- `Src/common`：基础设施层，封装 Socket 收发和文件路径工具
- `Src/server`：服务端协议解析、业务处理、并发连接管理
- `Src/client`：客户端交互式命令行与协议驱动
- `Doc`：实验报告与使用说明

为降低实验复杂度，本项目实现的是单连接“简化 FTP 协议”，即控制命令与文件数据共用一个 TCP 连接，但通过状态行、`SIZE` 行和固定字节数的二进制数据进行严格分段。

## 4. 程序流程图

### 4.1 服务端流程

```mermaid
flowchart TD
    A[启动服务端] --> B[WSAStartup]
    B --> C[创建 server_root 和 users.txt]
    C --> D[bind + listen]
    D --> E[accept 客户端]
    E --> F[创建线程处理会话]
    F --> G[发送 220]
    G --> H[接收命令行]
    H --> I{命令类型}
    I -->|REGISTER| J0[校验并持久化用户]
    I -->|USER/PASS| J[认证]
    I -->|PWD/CWD/LIST| K[目录业务]
    I -->|RETR/STOR| L[文件传输]
    I -->|QUIT| M[发送 221 并关闭]
    J0 --> H
    J --> H
    K --> H
    L --> H
```

### 4.2 客户端流程

```mermaid
flowchart TD
    A[启动客户端] --> B[WSAStartup]
    B --> C[连接服务端]
    C --> D[接收 220]
    D --> E[用户输入命令]
    E --> F{命令类型}
    F -->|普通命令| G[发送命令并接收响应]
    F -->|LIST/RETR| H[接收 150 + SIZE + 数据 + 226]
    F -->|STOR| I[发送命令后接收 150]
    I --> J[发送 SIZE + 文件数据]
    J --> K[接收 226]
    G --> E
    H --> E
    K --> E
```

## 5. 主要模块说明

### 5.1 SocketUtil

职责：

- `WSAStartup` / `WSACleanup` 生命周期封装
- `sendAll`：循环 `send`，处理部分发送
- `recvAll`：循环 `recv`，处理部分接收
- `sendLine` / `recvLine`：按 `\r\n` 文本协议收发

### 5.2 FileUtil

职责：

- 目录创建
- 文件大小查询
- 目录列表生成
- 远程路径规范化与根目录约束检查
- 显示路径转换

### 5.3 FTPServer

职责：

- 监听端口与接受连接
- 为每个客户端创建独立线程
- 维护会话状态：用户名、登录状态、当前目录
- 处理 `REGISTER / USER / PASS / PWD / CWD / LIST / RETR / STOR / QUIT`
- 负责用户注册校验、`users.txt` 持久化和用户目录初始化

### 5.4 FTPClient

职责：

- 建立 TCP 连接
- 提供交互式命令行
- 根据不同命令驱动协议收发
- 将下载文件保存到 `client_downloads`

## 6. 主要接口调用关系

```text
main.cpp
  -> SocketRuntime
  -> FTPServer / FTPClient

FTPServer
  -> SocketUtil::recvLine / sendLine / sendAll / recvAll
  -> FileUtil::resolvePath / listDirectory / fileSize / ensureDirectory

FTPClient
  -> SocketUtil::recvLine / sendLine / sendAll / recvAll
  -> FileUtil::fileSize / ensureDirectory / ensureParentDirectory
```

## 7. FTP 命令和响应码设计

### 7.1 命令

```text
REGISTER <username> <password>
USER <username>
PASS <password>
PWD
CWD <path>
LIST
RETR <filename>
STOR <local_file> [remote_filename]
QUIT
```

### 7.2 响应码

| 响应码 | 含义 |
| --- | --- |
| 200 | 注册成功 |
| 220 | 服务已就绪 |
| 221 | 连接关闭 |
| 226 | 传输完成 |
| 230 | 登录成功 |
| 250 | 目录切换成功 |
| 257 | 返回当前目录 |
| 331 | 用户名已接收，等待密码 |
| 400 | 用户名或密码非法 |
| 409 | 用户已存在 |
| 500 | 未知命令或参数错误 |
| 503 | 命令顺序错误 |
| 530 | 未登录或认证失败 |
| 550 | 文件或目录不可用 |

## 8. 用户注册流程

```mermaid
sequenceDiagram
    participant C as Client
    participant S as Server
    C->>S: REGISTER alice Alice123
    S->>S: 校验用户名和密码格式
    S->>S: 检查用户是否已存在
    S->>S: 更新 users.txt
    S->>S: 创建 home/alice
    S-->>C: 200 Register success
```

注册规则：

- 用户名只允许字母、数字、下划线、短横线
- 用户名长度 `3` 到 `32`
- 密码长度至少 `6`

## 9. 文件上传流程

```mermaid
sequenceDiagram
    participant C as Client
    participant S as Server
    C->>S: STOR test.txt
    S-->>C: 150 Ready to receive file data
    C->>S: SIZE 123
    C->>S: 123 bytes binary
    S-->>C: 226 Transfer complete
```

上传时服务端先检查目标路径是否仍位于用户根目录内，然后创建父目录，最后循环 `recv` 写入文件。

## 10. 文件下载流程

```mermaid
sequenceDiagram
    participant C as Client
    participant S as Server
    C->>S: RETR test.txt
    S-->>C: 150 Opening data transfer
    S-->>C: SIZE 123
    S-->>C: 123 bytes binary
    S-->>C: 226 Transfer complete
```

下载时服务端先取得文件长度，再循环 `send`，客户端依据 `SIZE` 循环 `recv`，直到收满全部字节。

## 11. 多客户端并发处理说明

- 主线程负责 `accept`
- 每个客户端连接由独立 `std::thread` 处理
- 用户配置表在启动时读入，注册写入时使用互斥锁保护
- 每个线程维护自己的 `Session`，互不干扰

这种模型足以满足课程实验要求，结构直观，便于调试。

## 12. 路径安全和用户目录隔离说明

本项目将每个用户的根目录固定为：

```text
server_root/home/<username>/
```

处理 `CWD`、`RETR`、`STOR` 时的步骤：

1. 将输入路径与当前工作目录拼接
2. 将路径中的 `\` 统一为 `/`
3. 使用 `lexically_normal()` 消除 `.` 和 `..`
4. 判断结果路径是否仍以用户根目录为前缀

因此即使客户端发送 `../`，也不能越出自己的用户目录。

## 13. 用户目录初始化说明

- 默认用户 `user`、`guest` 在首次启动服务端时写入 `server_root/users.txt`
- 新用户注册成功后自动创建：

```text
server_root/home/<username>/
```

- 服务端重启后会重新加载 `users.txt`，新用户仍可继续登录

## 14. 测试过程和结果

### 12.1 测试步骤

1. 启动服务端：`bin\ftp_server.exe 2121`
2. 启动客户端：`bin\ftp_client.exe 127.0.0.1 2121`
3. 输入：

```text
REGISTER alice Alice123
USER alice
PASS Alice123
LIST
STOR test.txt
RETR test.txt
REGISTER alice Alice123
REGISTER ab 123
QUIT
```

4. 重启服务端，再使用 `USER alice` 和 `PASS Alice123` 登录
5. 再启动第二个客户端，重复登录，验证并发访问能力
6. 执行 `CWD ..`、`RETR ../users.txt` 等非法路径操作，验证越界拦截

### 12.2 预期结果

- 注册成功返回 `200`
- 登录成功返回 `230`
- 重复注册返回 `409`
- 非法用户名或过短密码返回 `400`
- 目录列表传输前返回 `150`，完成后返回 `226`
- 上传和下载都能正确完成，文件内容一致
- 非法路径返回 `550`
- 重启服务端后新注册用户仍可登录
- 第二个客户端可独立操作自己的会话

## 15. 遇到的问题和解决方法

### 问题 1：单次 `send/recv` 不能保证完整收发

解决：

- 使用 `sendAll` 和 `recvAll` 循环处理剩余字节

### 问题 2：控制命令和文件数据复用同一连接时容易混淆边界

解决：

- 规定统一时序：状态行 -> `SIZE` 行 -> 固定长度二进制 -> 完成状态行

### 问题 3：路径穿越风险

解决：

- 对路径进行规范化，并做根目录前缀检查

### 问题 4：注册并发写入 `users.txt` 的一致性

解决：

- 为用户表读写增加互斥锁，并在注册时同步更新内存用户表和持久化文件

## 16. 总结

本实验完成了一个基于 `Winsock2` 的简化 FTP 客户端/服务器系统，实现了用户注册、登录认证、目录管理、文件上传下载、并发处理与路径安全控制。项目结构清晰，协议简单可控，适合课程实验场景，也便于后续扩展如删除文件、创建目录、断点续传等功能。
