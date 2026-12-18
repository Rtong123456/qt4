# ChatRoom —— 多线程多用户聊天室（Qt 实验四）

基于 QTcpServer / QTcpSocket 实现的客户机—服务器聊天室示例，服务器端使用线程池并发处理连接，
包含广播、私聊、在线用户列表、心跳保活、日志落盘等功能。

## 目录结构

```
ChatRoom.pro              subdirs 总工程
common/                  客户端与服务器共用
  chatprotocol.h/.cpp    行分隔 JSON 协议：编解码、时间戳、系统/用户列表/错误消息构造
server/
  main.cpp               程序入口
  serverwindow.h/.cpp    服务器界面与交互
  chatserver.h/.cpp      QTcpServer 子类：监听、信号量限流、把连接交给线程池
  clienttask.h/.cpp      每个连接一个任务（QRunnable），在池线程里跑读写循环
  chathub.h/.cpp         聊天室核心：用户表、广播、私聊路由、心跳检查（QMutex 保护）
  logthread.h/.cpp       日志线程（继承 QThread，重写 run）
  heartbeatworker.h/.cpp 心跳线程（QObject + moveToThread + QTimer）
client/
  main.cpp
  clientwindow.h/.cpp    客户端界面、JSON 收发、用户列表、私聊
screenshots/             运行与测试截图
```

## 编译

用 Qt Creator 打开 `ChatRoom.pro` 直接构建，或命令行：

```
qmake ChatRoom.pro -spec win32-g++
mingw32-make -j8
```

产物输出到 `bin/`。首次在别的机器运行前执行 `windeployqt chatserver.exe`、`windeployqt chatclient.exe` 拷贝依赖。

代码只使用 Qt5/Qt6 通用接口（`QTcpSocket::error` 与 `errorOccurred` 用 `QT_VERSION` 宏区分），
在 Qt 5.12.11 与 Qt 6.11.2 下均可编译。

## 运行

1. 启动 `chatserver.exe`，端口默认 8888，点“启动服务器”。
2. 启动多个 `chatclient.exe`，填昵称、点“连接”。
3. 输入框回车或 Ctrl+Enter 发送；要私聊时在“发送给”里选用户（或双击右侧用户列表）。

## 协议

一行一个 JSON 对象，以 `\n` 作消息边界，解决 TCP 粘包/拆包：

```
{"type":"login","name":"Alice"}                      客户端 -> 服务器
{"type":"chat","text":"大家好"}                       客户端 -> 服务器
{"type":"private","to":"Bob","text":"你好"}           客户端 -> 服务器
{"type":"logout"}                                    客户端 -> 服务器
{"type":"pong"}                                      客户端 -> 服务器（心跳应答）

{"type":"login_ok","name":"Alice"}                    服务器 -> 客户端
{"type":"login_fail","reason":"昵称已被占用"}
{"type":"chat","from":"Alice","text":"大家好","time":"20:31:02"}
{"type":"private","from":"Bob","to":"Alice","text":"你好","time":"20:31:05","self":true}
{"type":"system","text":"Alice 加入了聊天室","time":"20:31:02"}
{"type":"userlist","users":["Alice","Bob"]}
{"type":"error","text":"目标用户不存在"}
{"type":"ping"}                                      服务器 -> 客户端
```

## 线程模型

| 线程 | 承担的任务 | 主要对象 |
| --- | --- | --- |
| 主线程 | 监听、路由、界面刷新 | QTcpServer、ChatHub、ServerWindow |
| QThreadPool 工作线程 | 单连接的阻塞读写、解析 | ClientTask（每连接一个），socket 在 run() 内创建 |
| LogThread | 写 server.log | 队列 + QWaitCondition |
| 心跳线程 | 15s 发 ping、60s 无数据踢人 | HeartbeatWorker（moveToThread） |

跨线程只允许三种方式：`postMessage()` 加锁入队、原子标志 `requestStop()`、信号槽队列连接。