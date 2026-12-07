# 多用户聊天室（Qt 实验四 · 多线程程序设计）

东莞理工学院《Qt 应用程序开发》实验四作业：基于客户机/服务器模型的多用户聊天室，
服务器为每个连接开一个会话线程，广播交给 `QThreadPool` 执行，服务器与客户端之间的
消息统一使用“紧凑 JSON + `\n`”分帧。

- 姓名：陈福明
- 学号：2024414290102
- 班级：24 级软件卓越 1 班

## 一、目录结构

```
ChatRoom/
├── ChatRoom.pro          subdirs 总工程（server + client 两个子项目）
├── common/               两端共用代码
│   ├── chatprotocol.h    帧格式、消息类型、编码/拆包/解析
│   ├── appstyle.h        统一 QSS 与字体
│   └── app.manifest      Windows 程序清单（声明 DPI 感知）
├── server/               服务器端
│   ├── main.cpp          入口，支持 --port / --log
│   ├── chatserver.*      会话管理、协议处理、广播与线程池
│   ├── clientsession.*   一个连接一个线程（继承 QThread）
│   ├── serverwindow.*    服务器界面
│   └── app.rc            把程序清单编进 exe
├── client/               客户端
│   ├── main.cpp          入口，支持 --host / --port / --nick
│   ├── chatclient.*      QTcpSocket 封装：连接、收包、超时
│   ├── clientwindow.*    登录页 + 聊天页
│   └── app.rc
└── tests/
    ├── protocol_test.py  21 项断言的协议自动化测试
    └── demo_client.py    录屏演示用的脚本客户端
```

## 二、编译

用 Qt Creator 打开 `ChatRoom.pro` 直接构建即可（套件选 Desktop Qt 5.12.11 MinGW 64-bit）。

命令行方式（PowerShell，先把 Qt 与 MinGW 的 bin 目录加进 PATH）：

```powershell
$env:Path = "D:\software\Qt\Qt5.12.11\5.12.11\mingw73_64\bin;D:\software\Qt\Qt5.12.11\Tools\mingw730_64\bin;" + $env:Path
mkdir build; cd build
qmake ..\ChatRoom.pro -spec win32-g++
mingw32-make -j8
```

> 注意：如果工程放在含中文的路径下，qmake 生成的 Makefile 会把路径写成 `?`，
> 导致 `mingw32-make` 报 “Cannot find file”。可以先把工程复制/链接到纯英文路径
> （例如 `mklink /J D:\chatroom "…\ChatRoom"`）再编译。

产物：`build\server\release\server.exe`、`build\client\release\client.exe`。

## 三、运行

先启动服务器，再启动若干个客户端：

```powershell
.\server.exe --port 8888 --log server.log     # 不带参数则界面上手动点“启动服务器”
.\client.exe                                  # 不带参数：手动填 IP/端口/昵称
.\client.exe --host 127.0.0.1 --port 8888 --nick wliu    # 自动填表并登录，便于录屏
```

命令行参数只是为了录演示视频和自动化测试方便，正常使用直接在界面上操作即可。

## 四、通讯协议

TCP 是字节流，没有消息边界，因此每条消息都是 **一个 JSON 对象 + `\n`**，
接收端按 `\n` 切帧，天然解决粘包与拆包。

| 类型 | 方向 | 说明 |
| --- | --- | --- |
| `login` | C→S | `{"type":"login","text":"昵称"}` |
| `loginok` | S→C | `{"type":"loginok","username":"最终昵称","text":"欢迎…"}` |
| `newuser` | S→All | 有新用户加入 |
| `leave` | S→All | 有用户离开 |
| `userlist` | S→C | 全量在线用户列表 |
| `message` | C→S / S→All | 广播消息，带 `sender` |
| `private` | C→S / S→C | 私聊，服务器中转，只发给收发双方 |
| `system` | S→C | 服务器提示（如“请先登录再发言”） |
| `logout` | C→S | 客户端主动退出 |

重名时服务器自动加 `*`（例如第二个 `wliu` 变成 `wliu*`），并全量广播新的用户列表，
保证各客户端看到的列表一致。

## 五、测试

```powershell
cd tests
python protocol_test.py ..\build\server\release\server.exe 8899
```

脚本会自动拉起服务器并跑 6 组场景（多客户端在线与重名、广播去重、私聊隔离、
RST 异常断开、40 条连发、FIN 正常退出），共 21 项断言，日志写在同目录的
`server_test.log`。
## 六、运行截图

`docs/截图/` 下是实验报告用到的界面截图，按步骤编号：

| 文件 | 内容 |
| --- | --- |
| `01_客户端登录界面.png` | 登录页（服务器地址、端口、昵称） |
| `02_客户端聊天界面_四人在线.png` | 四个客户端在线时的聊天界面与用户列表 |
| `03_用户退出后列表刷新.png` | 一个客户端退出后其余端收到 leave 与刷新后的列表 |
| `04_服务器界面与收发日志.png` | 服务器监听状态、在线人数与实时日志 |
| `05_另一客户端视角_无重复广播.png` | 另一客户端看到同一份消息，广播不重不漏 |
| `06_服务器日志_断开记录.png` | 连接与断开日志（含断开原因） |
| `07_第三个客户端视角.png` | 第三个客户端上的同一份用户列表 |
| `08_服务器日志_JSON解析.png` | 服务器解析 login / message 的 JSON 与逐条 Sending to |