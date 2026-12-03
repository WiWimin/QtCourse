# -*- coding: utf-8 -*-
"""
多用户聊天室协议 / 并发连通性测试（不依赖界面操作）

用法：
    python protocol_test.py <server.exe 路径> [端口]

它会自动启动服务器进程，然后用原始 socket 模拟多个客户端，依次验证：
    1) 三个客户端同时在线，用户列表在每端是否一致
    2) 重名登录是否被服务器自动改名（wliu -> wliu*）
    3) 广播消息是否每个客户端都收到，且只收到一次
    4) 服务器中转私聊，是否只有收发双方收到
    5) 客户端异常断开（RST）后，其余客户端的用户列表是否及时刷新
    6) 连续快速发送 40 条消息，是否不丢不重
结果以 PASS / FAIL 逐条打印，服务器日志打印在最后，便于对照实验报告。
"""
import json
import os
import socket
import struct
import subprocess
import sys
import time

RESULTS = []


def check(title, ok, detail=""):
    RESULTS.append((title, ok, detail))
    print(("  [PASS] " if ok else "  [FAIL] ") + title + (("  -> " + detail) if detail else ""))


class Client:
    def __init__(self, port, nickname):
        self.sock = socket.create_connection(("127.0.0.1", port), timeout=5)
        self.buf = b""
        self.nickname = nickname
        self.send({"type": "login", "text": nickname})

    def send(self, obj):
        self.sock.sendall((json.dumps(obj, ensure_ascii=False) + "\n").encode("utf-8"))

    def read(self, timeout=0.8):
        msgs = []
        deadline = time.time() + timeout
        while True:
            remain = deadline - time.time()
            if remain <= 0:
                break
            self.sock.settimeout(remain)
            try:
                data = self.sock.recv(65536)
            except socket.timeout:
                break
            if not data:
                break
            self.buf += data
            while b"\n" in self.buf:
                line, self.buf = self.buf.split(b"\n", 1)
                if line.strip():
                    msgs.append(json.loads(line.decode("utf-8")))
        return msgs

    def abort(self):
        """模拟客户端异常退出：用 RST 直接断链，不发 FIN"""
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
        self.sock.close()

    def close(self):
        try:
            self.sock.close()
        except OSError:
            pass


def last_userlist(msgs):
    for msg in reversed(msgs):
        if msg.get("type") == "userlist":
            return msg.get("userlist")
    return None


def main():
    exe = sys.argv[1]
    port = int(sys.argv[2]) if len(sys.argv) > 2 else 8899

    env = dict(os.environ)
    env["PATH"] = r"D:\software\Qt\Qt5.12.11\5.12.11\mingw73_64\bin;" + env.get("PATH", "")

    print("启动服务器：%s --port %d" % (exe, port))
    log_path = os.path.splitext(exe)[0] + "_test.log"
    if os.path.exists(log_path):
        os.remove(log_path)
    proc = subprocess.Popen([exe, "--port", str(port), "--log", log_path], env=env,
                            stdout=subprocess.DEVNULL,
                            stderr=open(log_path + ".err", "wb"))

    # 等待服务器就绪：程序启动 + 自动监听需要一点时间，最多等 10 秒
    ready = False
    for _ in range(50):
        if proc.poll() is not None:
            print("服务器进程启动后立即退出，测试终止")
            return 1
        try:
            probe = socket.create_connection(("127.0.0.1", port), timeout=0.5)
            probe.close()
            ready = True
            break
        except OSError:
            time.sleep(0.2)
    if not ready:
        print("等待服务器监听超时")
        proc.terminate()
        return 1
    time.sleep(0.3)

    try:
        print("\n[1] 三个客户端同时在线 + 重名处理")
        a = Client(port, "wliu")
        time.sleep(0.4)
        b = Client(port, "wliu")
        time.sleep(0.4)
        c = Client(port, "wliu1")
        time.sleep(0.8)

        ma, mb, mc = a.read(), b.read(), c.read()

        ok_a = next((m.get("username") for m in ma if m.get("type") == "loginok"), None)
        ok_b = next((m.get("username") for m in mb if m.get("type") == "loginok"), None)
        ok_c = next((m.get("username") for m in mc if m.get("type") == "loginok"), None)

        check("客户端 A 登录成功", ok_a == "wliu", "登录返回昵称=%s" % ok_a)
        check("客户端 B 重名被自动改名", ok_b == "wliu*", "登录返回昵称=%s" % ok_b)
        check("客户端 C 登录成功", ok_c == "wliu1", "登录返回昵称=%s" % ok_c)

        ua, ub, uc = last_userlist(ma), last_userlist(mb), last_userlist(mc)
        check("三个客户端看到同一份用户列表", ua == ub == uc and ua is not None
              and len(ua) == 3, "A=%s B=%s C=%s" % (ua, ub, uc))
        check("用户列表内容正确", ua == ["wliu", "wliu*", "wliu1"], str(ua))

        print("\n[2] 广播消息")
        a.send({"type": "message", "text": "大家好，我是 wliu"})
        time.sleep(0.6)
        ma, mb, mc = a.read(), b.read(), c.read()

        def has_chat(msgs, sender, text):
            return any(m.get("type") == "message" and m.get("sender") == sender
                       and m.get("text") == text for m in msgs)

        check("发送者自己收到广播（用于回显）", has_chat(ma, "wliu", "大家好，我是 wliu"))
        check("客户端 B 收到广播", has_chat(mb, "wliu", "大家好，我是 wliu"))
        check("客户端 C 收到广播", has_chat(mc, "wliu", "大家好，我是 wliu"))
        total = sum(1 for m in mb if m.get("type") == "message")
        check("广播未重复投递", total == 1, "B 收到 message 条数=%d" % total)

        print("\n[3] 私聊（服务器中转）")
        a.send({"type": "private", "to": "wliu1", "text": "只发给 C 的悄悄话"})
        time.sleep(0.6)
        ma, mb, mc = a.read(), b.read(), c.read()

        def has_private(msgs):
            return any(m.get("type") == "private" and m.get("text") == "只发给 C 的悄悄话"
                       for m in msgs)

        check("目标客户端 C 收到私聊", has_private(mc))
        check("发送者 A 收到回显", has_private(ma))
        check("无关客户端 B 收不到私聊", not has_private(mb))

        print("\n[4] 客户端异常断开（RST）")
        c.abort()
        time.sleep(0.8)
        ma, mb = a.read(), b.read()
        ua, ub = last_userlist(ma), last_userlist(mb)
        left = any(m.get("type") == "leave" and m.get("username") == "wliu1"
                   for m in ma + mb)
        check("服务器检测到异常断开并广播 leave", left)
        check("异常断开后 A 的用户列表已刷新", ua == ["wliu", "wliu*"], str(ua))
        check("异常断开后 B 的用户列表已刷新", ub == ["wliu", "wliu*"], str(ub))
        check("异常断开未导致服务器崩溃", proc.poll() is None)

        print("\n[5] 连续快速发送 40 条消息")
        for i in range(40):
            a.send({"type": "message", "text": "快速消息-%02d" % i})
        time.sleep(1.2)
        ma, mb = a.read(1.5), b.read(1.5)
        got_a = sorted(m.get("text") for m in ma if m.get("type") == "message")
        got_b = sorted(m.get("text") for m in mb if m.get("type") == "message")
        expect = sorted("快速消息-%02d" % i for i in range(40))
        check("发送端 40 条全部回显且不重复", got_a == expect,
              "收到 %d 条" % len(got_a))
        check("接收端 40 条全部到达且不重复", got_b == expect,
              "收到 %d 条" % len(got_b))
        check("大量消息后服务器仍在运行", proc.poll() is None)

        print("\n[6] 客户端主动关闭（FIN）")
        b.close()
        time.sleep(0.8)
        ma = a.read()
        ua = last_userlist(ma)
        check("正常退出后用户列表同步", ua == ["wliu"], str(ua))

        a.close()
        time.sleep(0.5)
        check("全部客户端退出后服务器仍在运行", proc.poll() is None)

    finally:
        proc.terminate()
        try:
            proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proc.kill()

    passed = sum(1 for _, ok, _ in RESULTS if ok)
    print("\n===== 测试合计：%d 项通过 / %d 项 =====\n" % (passed, len(RESULTS)))
    return 0 if passed == len(RESULTS) else 1


if __name__ == "__main__":
    sys.exit(main())