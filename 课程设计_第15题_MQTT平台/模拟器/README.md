# IoT 设备模拟器（device_sim.py）

第 15 题《MQTT 物联网设备管理与消息监控平台》配套的独立模拟器。作为**独立进程**通过本地 Broker 与 Qt 平台通信，不在平台界面内伪造数据。

## 环境

- Python 3.13
- paho-mqtt 2.2.0（`pip install paho-mqtt`）
- 本地 Mosquitto（服务名 `mosquitto`，`127.0.0.1:1883`）

## 启动

```bash
python device_sim.py                       # 5 台设备按配置一直运行
python device_sim.py --duration 30         # 30 秒后自动退出
python device_sim.py --only esp32-01,esp32-02
python device_sim.py --verbose             # 打印每条遥测
```

## 故障注入

```bash
python device_sim.py --fault esp32-02:malformed      # 非法 JSON
python device_sim.py --fault esp32-03:badfield       # 缺 device_id
python device_sim.py --fault esp32-04:dup            # 同 seq 重发
python device_sim.py --fault esp32-05:noack          # 收到命令不应答
python device_sim.py --fault-all slowack             # 8 秒后应答（超时）
python device_sim.py --fault esp32-05:offline        # 25 秒后停止上报
```

| 故障 | 触发方式 | 对应测试用例 |
|---|---|---|
| malformed | 每 3 条遥测夹 1 条截断 JSON | T02 非法报文 |
| badfield | 每 3 条遥测夹 1 条缺 device_id | T02 |
| dup | 每条遥测同 seq 重发 | 重复消息去重 |
| noack | 收命令不回 ack | T04 命令超时 |
| slowack | 8 秒后才 ack | T04 |
| offline | 运行 25 秒后停止上报 | T05 离线判定 |

## 已验证行为（2026-12-14）

| 场景 | 结果 |
|---|---|
| 5 台设备 15 秒 | 62 条报文：telemetry 40、heartbeat 15、event 5、cmd_ack 1；无重复、无非法 |
| 命令下发 seq=2001 | 500ms 后收到 `iot/esp32-01/cmd/ack`，seq 与请求一致，status=ok |
| malformed | 捕获到 2 条不可解析报文 |
| badfield | 捕获到 2 条 `device_id` 缺失报文 |
| dup | 7 组同 seq 重复遥测 |
| noack | 命令被接收但 8 秒内无 ack |
| offline | 第 25 秒起停发，报文数明显少于对照设备 |

## 输出

- 标准输出：`时:分:秒.毫秒 [设备ID] 内容`
- `analyze.py cap.txt` 可统计抓包文件中的消息类型、设备分布、重复与非法报文

## 说明

模拟器只做"设备侧"的事：按周期上报、应答命令、按需注入故障。它不写数据库、不维护界面，符合任务书"模拟器应作为独立程序、通过通信接口发送结构化消息"的要求。
