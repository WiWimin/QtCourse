"""演示辅助脚本：用一个脚本客户端模拟“第 4 个用户 wliu1”，
这样截图里既有重名被改成 wliu1* 的效果，也有真实的聊天内容。

用法：python demo_client.py <port> [停留秒数]
"""
import json
import socket
import sys
import time

port = int(sys.argv[1]) if len(sys.argv) > 1 else 8901
stay = float(sys.argv[2]) if len(sys.argv) > 2 else 6.0


def frame(obj):
    return (json.dumps(obj, ensure_ascii=False) + "\n").encode("utf-8")


sock = socket.create_connection(("127.0.0.1", port), timeout=5)
sock.sendall(frame({"type": "login", "text": "wliu1"}))
time.sleep(0.5)
sock.sendall(frame({"type": "message", "text": "大家好，我是 wliu1，这条是广播消息"}))
time.sleep(0.4)
sock.sendall(frame({"type": "message", "text": "服务器会把消息转发给所有在线用户"}))
time.sleep(0.4)
sock.sendall(frame({"type": "private", "to": "wliu", "text": "wliu，这条只有你能看到"}))
time.sleep(0.4)
sock.sendall(frame({"type": "message", "text": "用 40 条连发也不会丢，稍后我退出，大家看用户列表变化"}))
time.sleep(stay)
sock.close()