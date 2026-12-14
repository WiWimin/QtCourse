# IoT-MQTT Monitor（MQTT 物联网设备管理与消息监控平台）

《Qt 应用程序开发》2026 秋季学期课程设计，题库第 15 题。
东莞理工学院 计算机科学与技术学院 24 软件卓越 1 班 ｜ 2024414290102 陈福明

一个 Qt 桌面端 MQTT 客户端：接入本地 Mosquitto Broker，接收设备遥测/心跳/事件，解析入库并在五个页面展示；
支持下发控制命令、按 seq 匹配应答、超时判定与重试；配套一个独立运行的 Python 设备模拟器，无硬件即可完整演示。

---

## 1. 运行环境

| 项 | 版本 / 说明 |
|---|---|
| Qt | 5.12.11（mingw73_64），额外自编译 QtMqtt 5.12.11 装入 Qt 目录 |
| 编译器 | MinGW 7.3.0 64-bit（`Qt\Tools\mingw730_64`） |
| 构建系统 | qmake 3.1（`mqtt_monitor.pro`），无 CMake |
| 操作系统 | Windows 10/11 x64 |
| C++ 标准 | C++11 |
| Broker | Mosquitto 2.1.4，注册为 Windows 服务，监听 127.0.0.1:1883，允许匿名 |
| 模拟器 | Python 3.13 + paho-mqtt 2.2.0 |
| 图标资源 | Lucide（ISC 许可），SVG 经 `.qrc` 打包 |

**注意**：Qt 5.12 官方安装包不含 MQTT 模块，需要自行编译 qtmqtt 并 install 到 Qt 目录，之后 `QT += mqtt` 才会生效。
Windows 下编译 qtmqtt 需保证 perl 在 PATH 中（`C:\Program Files\Git\usr\bin`），且建议**就地构建**（影子构建时 syncqt 对盘符路径可能报错）。

## 2. 目录结构

```
mqtt_monitor/
├─ mqtt_monitor.pro          # 工程文件：QT += core gui network sql mqtt
├─ mqtt_monitor.qrc          # 图标资源（/icons/<color>/<name>.svg）
├─ resources/icons/          # Lucide SVG，gray/blue/white/amber/red 五套色值
└─ src/
   ├─ main.cpp               # 入口：注册元类型、窗口图标、启动参数
   ├─ core/                  # 通信与业务：mqttclientworker、messageparser、commandmanager、messagetypes
   ├─ data/                  # 持久化与模型：databasemanager、4 个 TableModel、topictreemodel
   └─ ui/                    # 界面：mainwindow、pages（5 个页面）、messagefilterproxy、theme.h、icons.h
```

## 3. 构建步骤

```powershell
# 1) 准备 PATH：Qt bin + MinGW bin（+ perl）
$env:PATH = "D:\software\Qt\Qt5.12.11\5.12.11\mingw73_64\bin;D:\software\Qt\Qt5.12.11\Tools\mingw730_64\bin;C:\Program Files\Git\usr\bin;" + $env:PATH

# 2) qmake + make（改了 .qrc 或 .pro 必须重跑 qmake）
cd <工程目录>\build
qmake ..\mqtt_monitor.pro -spec win32-g++ "CONFIG+=release"
mingw32-make -j4
```

产物：`build\release\IotMqttMonitor.exe`。数据库首次运行时自动创建在 **exe 同级 `data\iot_monitor.db`**，删除该文件（连同 `-shm`/`-wal`）即重置数据。
也可在 Qt Creator 4.15 中直接打开 `mqtt_monitor.pro`，选择 Desktop Qt 5.12.11 MinGW 64-bit 套件构建。

## 4. 运行方式

```powershell
# 1) Broker（已注册为服务，通常无需手动启动）
net start mosquitto

# 2) 设备模拟器（独立进程，5 台设备）
cd ..\sim
python device_sim.py

# 3) 平台
<工程目录>\build\release\IotMqttMonitor.exe
```

模拟器常用参数：

```powershell
python device_sim.py --duration 60                       # 只跑 60 秒
python device_sim.py --only esp32-01,esp32-02            # 只启动指定设备
python device_sim.py --fault esp32-02:malformed          # 注入故障（可多次指定）
python device_sim.py --fault-all offline                 # 全部设备统一故障
```

故障类型：`malformed`（截断 JSON）、`badfield`（缺 device_id）、`noack`、`slowack`、`dup`、`offline`、`none`。

平台启动参数（仅用于演示与截图，不影响正常使用）：

| 参数 | 作用 |
|---|---|
| `--page N` | 启动后直接显示第 N 页（0 总览、1 设备、2 消息、3 命令、4 事件） |
| `--history N` | 消息页时间档：0 实时 / 1 一分钟 / 2 十分钟 / 3 今天 |
| `--topic iot/esp32-01/telemetry` | 启动即按该 Topic 前缀过滤（配合 Topic 树） |
| `--demo-cmd` | 连接 2 s 后按脚本下发三条命令（含一条超时） |
| `--demo-events` | 自动确认/关闭最新三条事件（演示三种处理状态） |
| `--demo-broadcast` | 向 5 台在线设备广播一条命令 |

## 5. 通信协议摘要

Topic 采用 `iot/{device_id}/{类型}` 四段式，平台统一订阅 `iot/#`，并同时校验 Topic 段与 `msg_type` 字段。

| 方向 | Topic | QoS | 载荷 |
|---|---|---|---|
| 设备→平台 | `iot/{id}/telemetry` | 1 | `{"device_id","msg_type":"telemetry","timestamp","seq","payload":{"temp","hum","lux"}}` |
| 设备→平台 | `iot/{id}/heartbeat` | 0 | `{"device_id","msg_type":"heartbeat","timestamp","seq","payload":{"rssi","uptime","name","group","fw"}}` |
| 设备→平台 | `iot/{id}/event` | 1 | `{"device_id","msg_type":"event","timestamp","seq","payload":{"level","code","message"}}` |
| 平台→设备 | `iot/{id}/cmd` | 1 | `{"device_id","msg_type":"cmd","seq","payload":{"command","params"}}` |
| 设备→平台 | `iot/{id}/cmd/ack` | 1 | `{"device_id","msg_type":"cmd_ack","seq","timestamp","payload":{"status","code","message"}}` |

- `timestamp` 为毫秒时间戳；`seq` 在上行为设备自增、在下行为平台自增；
- 缺失 `device_id` / `msg_type` / `timestamp` 或 JSON 解析失败 → 记入 `messages.valid=0` 并写明 `err_msg`，不进业务表；
- 心跳携带 `name/group/fw` 实现设备自描述，平台首次收到即自动建档，无需手工录入设备；
- 命令 5 s 未收到对应 `cmd_ack` 判 `timeout`，可重试；匹配使用 `seq + device_id` 双键（批量广播时避免串号）。

## 6. 数据库（SQLite）

| 表 | 关键字段 |
|---|---|
| devices | device_id(PK)、name、group_name、fw_version、status、last_seen |
| telemetry | id、device_id、ts、seq、temp、hum、lux、raw |
| events | id、device_id、level、code、message、ts、ack_state、note |
| commands | id、device_id、seq、command、params、state、sent_at、ack_at、retry、error |
| messages | id、topic、device_id、msg_type、raw、ts、valid、err_msg |

索引：`telemetry(device_id, ts)`、`messages(ts)`、`commands(seq)`。

## 7. 已知限制

- 不实现 MQTT Broker 服务端，不实现 MQTT 5.0、TLS 与账号认证（本地回环演示）；
- 未接入真实 ESP32，全部数据来自模拟器（真实设备可复用同一套 Topic 与报文格式）；
- 未做 Qt Charts 趋势图（本机未装该模块），趋势以统计卡与状态色块呈现；
- 未实现多 Broker 配置与消息回放；
- SQLite 写入集中在主线程（当前数据量下无卡顿），数据量更大时需迁入独立连接的工作线程。
