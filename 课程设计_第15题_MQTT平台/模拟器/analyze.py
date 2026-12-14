# -*- coding: utf-8 -*-
"""统计采集到的报文：按 msg_type / 设备计数，并检查非法报文与命令应答"""
import json, sys, collections

path = sys.argv[1]
rows = [l.rstrip("\n") for l in open(path, encoding="utf-8", errors="replace") if l.strip()]
by_type = collections.Counter()
by_dev = collections.Counter()
invalid = 0
seqs = collections.Counter()
acks = []

for line in rows:
    parts = line.split(" ", 1)
    if len(parts) < 2:
        continue
    topic, payload = parts[0], parts[1]
    try:
        obj = json.loads(payload)
    except Exception:
        invalid += 1
        continue
    mt = obj.get("msg_type", "(无类型)")
    dev = obj.get("device_id", "(无ID)")
    by_type[mt] += 1
    by_dev[dev] += 1
    if mt == "telemetry":
        seqs[(dev, obj.get("seq"))] += 1
    if mt == "cmd_ack":
        acks.append((dev, obj.get("seq"), obj.get("payload")))

print("总报文行数:", len(rows))
print("按消息类型:", dict(by_type))
print("按设备    :", dict(by_dev))
print("非法/无法解析:", invalid)
dup = {k: v for k, v in seqs.items() if v > 1}
print("重复遥测(同设备同seq):", dup if dup else "无")
print("命令应答:", acks if acks else "无")
