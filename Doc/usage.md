# 使用说明

## 1. 环境要求

- Windows
- MinGW g++
- C++17
- Winsock2 (`ws2_32`)

## 2. 编译命令

```powershell
New-Item -ItemType Directory -Force bin
```

```powershell
g++ -std=c++17 -Wall -Wextra -O2 -I Src/common Src/server/main.cpp Src/server/FTPServer.cpp Src/common/SocketUtil.cpp Src/common/FileUtil.cpp -lws2_32 -o bin/ftp_server.exe
```

```powershell
g++ -std=c++17 -Wall -Wextra -O2 -I Src/common Src/client/main.cpp Src/client/FTPClient.cpp Src/common/SocketUtil.cpp Src/common/FileUtil.cpp -lws2_32 -o bin/ftp_client.exe
```

## 3. 启动服务端

```powershell
bin\ftp_server.exe 2121
```

服务端首次启动时会自动创建 `server_root` 和默认用户文件：

```text
user:123456
guest:guest123
```

用户家目录位于：

```text
server_root/home/<username>/
```

## 4. 启动客户端

```powershell
bin\ftp_client.exe 127.0.0.1 2121
```

客户端首次启动时会自动创建下载目录：

```text
client_downloads/
```

`<host>` 支持 IPv4 地址和主机名，例如 `127.0.0.1`、`localhost`。

## 5. 支持命令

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
HELP
```

说明：

- `CWD` 支持相对路径和绝对路径，例如 `CWD docs`、`CWD /`
- `REGISTER` 要求用户名长度 `3` 到 `32`，只能包含字母、数字、下划线和短横线；密码长度至少 `6`
- `STOR` 第二个参数可省略，省略时默认取本地文件名
- 带空格的路径建议使用双引号，例如 `STOR "D:\tmp\my file.txt" "my file.txt"`

## 6. 运行示例

客户端输入：

```text
REGISTER alice Alice123
USER alice
PASS Alice123
PWD
LIST
QUIT
```

预期交互：

```text
220 Service ready
200 Register success
331 User name okay, need password
230 User logged in
257 "/"
150 Opening data transfer for directory list
...
226 Transfer complete
221 Goodbye
```

重复注册：

```text
REGISTER alice Alice123
```

预期响应：

```text
409 User already exists
```

非法参数示例：

```text
REGISTER ab 123
```

预期响应：

```text
400 Invalid username or password
```

已有默认用户示例：

```text
USER user
PASS 123456
PWD
LIST
STOR test.txt
RETR test.txt
QUIT
```

预期交互：

```text
220 Service ready
331 User name okay, need password
230 User logged in
257 "/"
150 Opening data transfer for directory list
...
226 Transfer complete
150 Ready to receive file data
226 Transfer complete
150 Opening data transfer
226 Transfer complete
221 Goodbye
```

## 7. 协议说明

这是一个单连接“简化 FTP 协议”：

1. 控制命令使用文本行，以 `\r\n` 结尾
2. 文件或目录列表传输前先发送状态行
3. 接着发送 `SIZE <bytes>`
4. 再发送指定字节数的二进制内容
5. 传输完成后再发送 `226 Transfer complete`

上传时序：

```text
Client -> Server: STOR test.txt
Server -> Client: 150 Ready to receive file data
Client -> Server: SIZE 123
Client -> Server: <123 bytes binary data>
Server -> Client: 226 Transfer complete
```

下载时序：

```text
Client -> Server: RETR test.txt
Server -> Client: 150 Opening data transfer
Server -> Client: SIZE 123
Server -> Client: <123 bytes binary data>
Server -> Client: 226 Transfer complete
```

## 8. 路径安全

- 服务端所有远程路径都解析到用户家目录下
- 使用 `lexically_normal()` 规范化路径
- 对解析结果执行根路径前缀检查
- 因此 `../` 不能越过 `server_root/home/<username>`
