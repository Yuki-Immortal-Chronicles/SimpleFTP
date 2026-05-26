# SimpleFTP 注册功能增量修改提示词

```text
请在当前 Windows + MinGW + C++17 + Winsock2 简化 FTP 项目基础上新增用户注册功能。

项目路径：
D:\codes\computer_network\simple-ftp-program

现有功能包括：
- FTPServer / FTPClient；
- USER / PASS / PWD / CWD / LIST / RETR / STOR / QUIT；
- 用户登录；
- 用户目录隔离；
- 文件上传和下载；
- README.md、Doc/usage.md、Doc/report.md。

新增功能要求：

1. 新增命令
   REGISTER <username> <password>

2. 服务端行为
   - 用户名不存在时创建新用户；
   - 注册成功后创建用户目录：
     server_root/home/<username>/
   - 注册成功返回：
     200 Register success
   - 用户名已存在返回：
     409 User already exists
   - 用户名或密码格式非法返回：
     400 Invalid username or password

3. 用户存储
   - 沿用当前项目的 users.txt 存储方式；
   - 新注册用户需要持久化保存；
   - 服务端重启后，新注册用户仍可登录。

4. 登录兼容
   - 现有 USER / PASS 登录流程保持可用；
   - 注册的新用户可以通过 USER / PASS 登录；
   - 登录成功仍返回 230 User logged in。

5. 输入校验
   - 用户名只允许字母、数字、下划线、短横线；
   - 用户名长度 3 到 32；
   - 密码长度至少 6。

6. 客户端行为
   - FTPClient 支持输入 REGISTER <username> <password>；
   - 帮助信息中加入 REGISTER；
   - 参数错误时提示：
     Usage: REGISTER <username> <password>

7. 文档更新
   - README.md 增加 REGISTER 命令说明；
   - Doc/usage.md 增加注册和登录示例；
   - Doc/report.md 增加用户注册流程、用户目录初始化和测试结果说明。

8. 保持现有功能
   - PWD / CWD / LIST / RETR / STOR / QUIT 仍正常；
   - 文件传输协议和 SIZE 传输逻辑不变；
   - 用户目录隔离和路径穿越防护不变；
   - 当前编译方式保持可用。

完成后请验证：
1. 编译服务端和客户端；
2. 启动服务端和客户端；
3. 执行 REGISTER alice Alice123；
4. 使用 USER alice 和 PASS Alice123 登录；
5. 重复注册 alice 应返回 409；
6. 非法用户名或过短密码应返回 400；
7. LIST / STOR / RETR 仍可正常使用。

最后请总结修改文件、编译命令和测试结果。
```
