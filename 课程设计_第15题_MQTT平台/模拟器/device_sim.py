#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
IoT 设备模拟器（第 15 题配套，独立程序）

设计要点：
1. 每台虚拟设备使用独立的 MQTT 客户端（独立 clientId），各自一个线程，
   通过本地 Broker(Broker 不可绕过) 与 Qt 平台通信，模拟真实节点行为；
2. 上报三类消息：telemetry / heartbeat / event，字段与 1.1 说明书一致；
3. 订阅 iot/{device_id}/cmd，收到命令后按配置延迟回 cmd/ack，回传相同 seq；
4. 支持故障注入，用于测试用例 T02/T04/T05：
     none       正常
     malformed  周期性发送截断的非法 JSON
     badfield   周期性发送缺少 device_id 的报文
     dup        每条遥测重复发送（相同 seq）
     noack      收到命令不回应答（测超时）
     slowack    延迟 8 秒才应答（超过平台 5 秒超时阈值）
     offline    N 秒后停止上报（测离线判定）

用法示例：
  python device_sim.py                      # 全部设备按配置运行
  python device_sim.py --duration 20        # 20 秒后自动退出
  python device_sim.py --only esp32-01,esp32-02
  python device_sim.py --fault esp32-02:malformed --fault esp32-05:noack
  python device_sim.py --config other.json --verbose
"""

import argparse
import json
import random
import signal
import sys
import threading
import time
from datetime import datetime

import paho.mqtt.client as mqtt

# paho-mqtt 2.x 必须显式声明回调 API 版本，1.x 没有该常量
try:
    from paho.mqtt.enums import CallbackAPIVersion
    _CALLBACK_VERSION = CallbackAPIVersion.VERSION2
except Exception:  # pragma: no cover - 兼容 1.x
    _CALLBACK_VERSION = None

_print_lock = threading.Lock()


def log(tag, msg):
    """带时间戳的线程安全输出"""
    line = "%s [%-11s] %s" % (datetime.now().strftime("%H:%M:%S.%f")[:-3], tag, msg)
    with _print_lock:
        print(line, flush=True)


def build_client(client_id):
    """创建 MQTT 客户端，兼容 paho 1.x / 2.x"""
    if _CALLBACK_VERSION is not None:
        return mqtt.Client(callback_api_version=_CALLBACK_VERSION, client_id=client_id)
    return mqtt.Client(client_id=client_id)


class SimDevice(threading.Thread):
    """一台虚拟设备：独立客户端 + 独立线程"""

    def __init__(self, cfg, broker, defaults, fault="none", verbose=False, duration=None):
        super().__init__(daemon=True, name=cfg["device_id"])
        self.cfg = cfg
        self.device_id = cfg["device_id"]
        self.name = cfg.get("name", self.device_id)
        self.group = cfg.get("group", "默认分组")
        self.fw = cfg.get("fw", "1.0.0")
        self.metrics = cfg.get("metrics", {})
        self.fault = fault
        self.verbose = verbose
        self.duration = duration

        self.host = broker.get("host", "127.0.0.1")
        self.port = int(broker.get("port", 1883))
        self.username = broker.get("username")
        self.password = broker.get("password")

        self.prefix = defaults.get("topic_prefix", "iot")
        self.telemetry_interval = float(defaults.get("telemetry_interval", 2.0))
        self.heartbeat_interval = float(defaults.get("heartbeat_interval", 5.0))
        self.ack_delay_ms = int(defaults.get("ack_delay_ms", 500))

        # 运行时状态
        self.seq = 0                     # 上报序号，单调递增
        self.boot_ts = time.time()
        self.values = {k: (lo + hi) / 2.0 for k, (lo, hi) in self.metrics.items()}
        self._stop = threading.Event()
        self.client = None
        self.offline_after = 25.0 if self.fault == "offline" else None
        self.telemetry_sent = 0

    # ---------- 工具 ----------
    def topic(self, tail):
        return "%s/%s/%s" % (self.prefix, self.device_id, tail)

    def next_seq(self):
        self.seq += 1
        return self.seq

    def now_ms(self):
        return int(time.time() * 1000)

    def drift(self):
        """数值在区间内做小幅随机游走，避免每次跳跃过大"""
        out = {}
        for key, (lo, hi) in self.metrics.items():
            cur = self.values.get(key, (lo + hi) / 2.0)
            step = (hi - lo) * 0.06
            cur += random.uniform(-step, step)
            cur = max(lo, min(hi, cur))
            self.values[key] = cur
            out[key] = round(cur, 1) if key not in ("lux",) else int(round(cur))
        return out

    def publish_json(self, tail, payload, qos=1):
        text = json.dumps(payload, ensure_ascii=False, separators=(",", ":"))
        self.client.publish(self.topic(tail), text, qos=qos)

    # ---------- MQTT 回调 ----------
    def on_connect(self, client, userdata, flags, reason_code, properties=None):
        if str(reason_code) not in ("0", "Success"):
            log(self.device_id, "连接失败: %s" % reason_code)
            return
        client.subscribe(self.topic("cmd"), qos=1)   # 只订阅自己的命令
        log(self.device_id, "已连接 Broker，订阅 %s" % self.topic("cmd"))

    def on_message(self, client, userdata, msg):
        try:
            payload = json.loads(msg.payload.decode("utf-8"))
        except Exception:
            log(self.device_id, "收到无法解析的命令报文，忽略")
            return

        seq = payload.get("seq")
        command = (payload.get("payload") or {}).get("command")
        params = (payload.get("payload") or {}).get("params") or {}
        log(self.device_id, "收到命令 seq=%s command=%s params=%s" % (seq, command, params))

        if self.fault == "noack":
            log(self.device_id, "[故障注入] noack：故意不应答 seq=%s" % seq)
            return

        delay = self.ack_delay_ms / 1000.0
        if self.fault == "slowack":
            delay = 8.0
            log(self.device_id, "[故障注入] slowack：延迟 8 秒应答")

        def reply():
            time.sleep(delay)
            ok = random.random() > 0.1          # 10% 概率返回失败，便于界面覆盖异常分支
            ack = {
                "device_id": self.device_id,
                "msg_type": "cmd_ack",
                "seq": seq,
                "timestamp": self.now_ms(),
                "payload": {
                    "status": "ok" if ok else "error",
                    "code": 0 if ok else 3,
                    "message": "executed" if ok else "device busy",
                },
            }
            self.publish_json("cmd/ack", ack)
            log(self.device_id, "已应答 seq=%s status=%s" % (seq, ack["payload"]["status"]))

        threading.Thread(target=reply, daemon=True).start()

    def on_disconnect(self, client, userdata, flags, reason_code=None, properties=None):
        log(self.device_id, "连接断开: %s" % reason_code)

    # ---------- 主循环 ----------
    def run(self):
        self.client = build_client(self.device_id)
        if self.username:
            self.client.username_pw_set(self.username, self.password)
        self.client.on_connect = self.on_connect
        self.client.on_message = self.on_message
        self.client.on_disconnect = self.on_disconnect

        try:
            self.client.connect(self.host, self.port, keepalive=30)
        except Exception as exc:
            log(self.device_id, "连接 Broker 失败: %s" % exc)
            return
        self.client.loop_start()

        start = time.time()
        next_tel = start
        next_hb = start
        next_event = start + random.uniform(6, 14)

        while not self._stop.is_set():
            now = time.time()
            if self.duration and now - start >= self.duration:
                break

            elapsed = now - start
            suppressed = self.offline_after is not None and elapsed >= self.offline_after
            if suppressed and not getattr(self, "_offline_logged", False):
                log(self.device_id, "[故障注入] offline：停止上报，模拟设备失联")
                self._offline_logged = True

            # 遥测
            if now >= next_tel:
                next_tel = now + self.telemetry_interval
                if not suppressed:
                    seq = self.next_seq()
                    data = self.drift()
                    if self.fault == "malformed" and self.telemetry_sent % 3 == 2:
                        # 截断的非法 JSON
                        raw = '{"device_id":"%s","msg_type":"telemetry","payload":{"temp":' % self.device_id
                        self.client.publish(self.topic("telemetry"), raw, qos=1)
                        log(self.device_id, "[故障注入] malformed：发送非法 JSON")
                    elif self.fault == "badfield" and self.telemetry_sent % 3 == 2:
                        # 缺少 device_id 必填字段
                        bad = {"msg_type": "telemetry", "timestamp": self.now_ms(),
                               "seq": seq, "payload": data}
                        self.publish_json("telemetry", bad)
                        log(self.device_id, "[故障注入] badfield：发送缺少 device_id 的报文")
                    else:
                        tel = {"device_id": self.device_id, "msg_type": "telemetry",
                               "timestamp": self.now_ms(), "seq": seq, "payload": data}
                        self.publish_json("telemetry", tel)
                        if self.fault == "dup":
                            self.publish_json("telemetry", tel)   # 相同 seq 重发一次
                            log(self.device_id, "[故障注入] dup：同一 seq 重发")
                        if self.verbose:
                            log(self.device_id, "上报 seq=%s %s" % (seq, data))
                    self.telemetry_sent += 1

            # 心跳
            if now >= next_hb:
                next_hb = now + self.heartbeat_interval
                if not suppressed:
                    hb = {"device_id": self.device_id, "msg_type": "heartbeat",
                          "timestamp": self.now_ms(), "seq": self.next_seq(),
                          "payload": {"rssi": random.randint(-75, -45),
                                      "uptime": int(elapsed),
                                      # 设备自描述：平台据此补全设备档案（名称/分组/固件）
                                      "name": self.name,
                                      "group": self.group,
                                      "fw": self.fw}}
                    self.publish_json("heartbeat", hb, qos=0)

            # 事件（温度超阈值 / 随机告警）
            if now >= next_event:
                next_event = now + random.uniform(10, 20)
                if not suppressed:
                    temp = self.values.get("temp", 25)
                    level = "warn" if temp > 28 else "info"
                    ev = {"device_id": self.device_id, "msg_type": "event",
                          "timestamp": self.now_ms(), "seq": self.next_seq(),
                          "payload": {"level": level,
                                      "code": "TEMP_HIGH" if level == "warn" else "DEV_ONLINE",
                                      "message": ("温度 %.1f℃ 超过阈值" % temp) if level == "warn"
                                                 else "设备运行正常"}}
                    self.publish_json("event", ev)
                    log(self.device_id, "上报事件 %s %s" % (level, ev["payload"]["code"]))

            time.sleep(0.1)

        # 退出：优雅断开
        try:
            self.client.loop_stop()
            self.client.disconnect()
        except Exception:
            pass
        log(self.device_id, "已停止（遥测 %d 条）" % self.telemetry_sent)

    def stop(self):
        self._stop.set()


def main():
    ap = argparse.ArgumentParser(description="IoT 设备模拟器（MQTT）")
    ap.add_argument("--config", default="sim_config.json", help="配置文件路径")
    ap.add_argument("--duration", type=float, default=None, help="运行秒数，缺省一直运行")
    ap.add_argument("--only", default="", help="只启动指定设备，逗号分隔")
    ap.add_argument("--fault", action="append", default=[],
                    help="故障注入，格式 device_id:fault，可多次指定")
    ap.add_argument("--fault-all", default="", help="给所有设备统一设置故障类型")
    ap.add_argument("--verbose", action="store_true", help="打印每条遥测")
    args = ap.parse_args()

    with open(args.config, "r", encoding="utf-8") as fp:
        conf = json.load(fp)

    broker = conf.get("broker", {})
    defaults = conf.get("defaults", {})
    devices = conf.get("devices", [])

    only = [s.strip() for s in args.only.split(",") if s.strip()]
    if only:
        devices = [d for d in devices if d["device_id"] in only]

    # 解析故障配置：设备自带 fault 字段，命令行可覆盖
    fault_map = {d["device_id"]: d.get("fault", "none") for d in devices}
    for item in args.fault:
        if ":" in item:
            dev, ft = item.split(":", 1)
            fault_map[dev.strip()] = ft.strip()
    if args.fault_all:
        fault_map = {k: args.fault_all for k in fault_map}

    log("SIM", "Broker %s:%s，启动 %d 台设备" % (broker.get("host"), broker.get("port"), len(devices)))
    threads = []
    for d in devices:
        ft = fault_map.get(d["device_id"], "none")
        sim = SimDevice(d, broker, defaults, fault=ft, verbose=args.verbose, duration=args.duration)
        sim.start()
        threads.append(sim)
        log("SIM", "%s(%s) 故障模式=%s" % (d["device_id"], d.get("name", ""), ft))

    def shutdown(*_):
        log("SIM", "收到停止信号，正在退出")
        for t in threads:
            t.stop()
        for t in threads:
            t.join(timeout=3)
        sys.exit(0)

    signal.signal(signal.SIGINT, shutdown)
    try:
        while any(t.is_alive() for t in threads):
            time.sleep(0.5)
        if args.duration:
            log("SIM", "达到运行时长 %.0fs，退出" % args.duration)
    except KeyboardInterrupt:
        shutdown()


if __name__ == "__main__":
    main()
