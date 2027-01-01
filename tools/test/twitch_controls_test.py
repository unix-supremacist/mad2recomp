#!/usr/bin/env python3
"""Headless check for item 10.3: Twitch channel-point controls end-to-end.

Starts local mock HTTP (Helix) and WebSocket (EventSub) servers on 127.0.0.1,
runs the retail recomp on the title screen with a scratch mods folder
(chaos.lua + twitch_controls.lua + libs + config), and verifies:
  - EventSub WebSocket handshake + session_welcome handling,
  - Helix subscription POST (type, version, condition, transport, auth headers),
  - reward notification title matching (trimmed, case-insensitive) -> mapped
    effect via the shared `effects.trigger` path (chaos logs the activation),
  - session_reconnect closes and reconnects after ~1 s, creates a new session
    and redoes the Helix subscription,
  - the OAuth token / client ID never appear in the game log.

Uses only plain ws:// and http:// local fixtures; live Twitch wss://https://
validation needs user credentials and is separate (Windows uses WinHTTP;
Linux/Android currently document wss/https as unavailable)."""
import base64
import hashlib
import json
import os
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
RUN = ROOT / "tools" / "test" / "run_game.sh"
WORK = Path(tempfile.mkdtemp(prefix="mad2-twitchcontrols-"))
GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
TOKEN = "oauth-token-SECRET-9f3a2b7c"
CLIENT_ID = "client-id-SECRET-71d4"


class Shared:
    def __init__(self):
        self.lock = threading.Lock()
        self.cond = threading.Condition(self.lock)
        self.http_requests = []
        self.ws_connections = []
        self.stop = threading.Event()

    def add_http(self, rec):
        with self.cond:
            self.http_requests.append(rec)
            self.cond.notify_all()

    def wait_http_for_session(self, session_id, timeout=4.0):
        end = time.time() + timeout
        with self.cond:
            while True:
                for r in self.http_requests:
                    sid = r.get("json", {}).get("transport", {}).get("session_id")
                    if sid == session_id:
                        return r
                left = end - time.time()
                if left <= 0:
                    return None
                self.cond.wait(left)


def make_http_server(shared):
    class Handler(BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"

        def log_message(self, *args):
            pass

        def do_POST(self):
            length = int(self.headers.get("Content-Length", "0") or 0)
            body = self.rfile.read(length)
            try:
                parsed = json.loads(body.decode("utf-8"))
            except Exception:
                parsed = {}
            rec = {
                "method": "POST",
                "path": self.path,
                "headers": {k.lower(): v for k, v in self.headers.items()},
                "body": body.decode("utf-8", errors="replace"),
                "json": parsed,
            }
            shared.add_http(rec)
            payload = json.dumps({"data": [{"id": "sub-%d" % len(shared.http_requests),
                                            "status": "enabled",
                                            "type": "channel.channel_points_custom_reward_redemption.add",
                                            "version": "1"}]}).encode("utf-8")
            self.send_response(202)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(payload)))
            self.send_header("Connection", "close")
            self.end_headers()
            self.wfile.write(payload)
            self.close_connection = True

    srv = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    srv.daemon_threads = True
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    return srv


def ws_frame_text(obj):
    data = json.dumps(obj, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
    header = bytearray([0x81])
    n = len(data)
    if n < 126:
        header.append(n)
    elif n < 65536:
        header.append(126)
        header += struct.pack("!H", n)
    else:
        header.append(127)
        header += struct.pack("!Q", n)
    return bytes(header) + data


def ws_read_headers(conn):
    buf = b""
    conn.settimeout(5.0)
    while b"\r\n\r\n" not in buf:
        chunk = conn.recv(4096)
        if not chunk:
            break
        buf += chunk
    head, _, rest = buf.partition(b"\r\n\r\n")
    lines = head.decode("iso-8859-1", errors="replace").split("\r\n")
    headers = {}
    for line in lines[1:]:
        if ":" in line:
            k, v = line.split(":", 1)
            headers[k.strip().lower()] = v.strip()
    return (lines[0] if lines else ""), headers, rest


def envelope(message_type, payload):
    return {
        "metadata": {
            "message_id": "msg-" + message_type,
            "message_type": message_type,
            "message_timestamp": "2026-12-31T00:00:00Z",
        },
        "payload": payload,
    }


def make_ws_server(shared, port, http_port):
    sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    sock.bind(("127.0.0.1", 0))
    sock.listen(8)
    sock.settimeout(0.2)
    ws_port = sock.getsockname()[1]

    def send_json(conn, obj):
        conn.sendall(ws_frame_text(obj))

    def handle(conn, index):
        try:
            request_line, headers, rest = ws_read_headers(conn)
            key = headers.get("sec-websocket-key", "")
            accept = base64.b64encode(hashlib.sha1((key + GUID).encode("ascii")).digest()).decode("ascii")
            resp = (
                "HTTP/1.1 101 Switching Protocols\r\n"
                "Upgrade: websocket\r\n"
                "Connection: Upgrade\r\n"
                "Sec-WebSocket-Accept: " + accept + "\r\n\r\n"
            ).encode("ascii")
            conn.sendall(resp)
            session_id = "sess-%d" % index
            rec = {"index": index, "request_line": request_line, "headers": headers,
                   "session_id": session_id}
            with shared.lock:
                shared.ws_connections.append(rec)
            send_json(conn, envelope("session_welcome", {
                "session": {
                    "id": session_id,
                    "status": "connected",
                    "connected_at": "2026-12-31T00:00:00Z",
                    "keepalive_timeout_seconds": 10,
                    "reconnect_url": None,
                }
            }))
            sub = shared.wait_http_for_session(session_id, timeout=4.0)
            rec["got_subscription"] = sub is not None
            title = "  reverse my controls  " if index == 1 else "Reverse My Controls"
            send_json(conn, envelope("notification", {
                "subscription": {
                    "id": "sub-%d" % index,
                    "status": "enabled",
                    "type": "channel.channel_points_custom_reward_redemption.add",
                    "version": "1",
                    "cost": 1,
                    "condition": {"broadcaster_user_id": "424242"},
                    "transport": {"method": "websocket", "session_id": session_id},
                    "created_at": "2026-12-31T00:00:00Z",
                },
                "event": {
                    "id": "redemption-%d" % index,
                    "broadcaster_user_id": "424242",
                    "broadcaster_user_login": "broadcaster",
                    "broadcaster_user_name": "Broadcaster",
                    "user_id": "1001",
                    "user_login": "viewer",
                    "user_name": "Viewer",
                    "user_input": "",
                    "status": "unfulfilled",
                    "reward": {"id": "reward-1", "title": title, "cost": 1, "prompt": ""},
                    "redeemed_at": "2026-12-31T00:00:00Z",
                },
            }))
            if index == 1:
                time.sleep(0.35)
                send_json(conn, envelope("session_reconnect", {
                    "session": {
                        "id": session_id,
                        "status": "reconnecting",
                        "keepalive_timeout_seconds": 10,
                        "reconnect_url": "ws://127.0.0.1:%d/ws" % ws_port,
                        "connected_at": "2026-12-31T00:00:00Z",
                    }
                }))
            # Drain client frames / detect close until stopped or test ends.
            conn.settimeout(0.1)
            deadline = time.time() + 6.0
            while not shared.stop.is_set() and time.time() < deadline:
                try:
                    data = conn.recv(4096)
                    if not data:
                        break
                except socket.timeout:
                    pass
                except OSError:
                    break
        except Exception as exc:  # keep test failure info in record/log
            with shared.lock:
                shared.ws_connections.append({"error": repr(exc)})
        finally:
            try:
                conn.close()
            except OSError:
                pass

    def accept_loop():
        index = 0
        while not shared.stop.is_set():
            try:
                conn, _ = sock.accept()
            except socket.timeout:
                continue
            except OSError:
                break
            index += 1
            threading.Thread(target=handle, args=(conn, index), daemon=True).start()

    threading.Thread(target=accept_loop, daemon=True).start()
    return sock, ws_port


def make_mods(ws_port, http_port):
    d = WORK / "mods"
    (d / "lib").mkdir(parents=True, exist_ok=True)
    (d / "data").mkdir(parents=True, exist_ok=True)
    shutil.copy(ROOT / "mods" / "chaos.lua", d / "chaos.lua")
    shutil.copy(ROOT / "mods" / "twitch_controls.lua", d / "twitch_controls.lua")
    for f in (ROOT / "mods" / "lib").glob("*.lua"):
        shutil.copy(f, d / "lib" / f.name)
    (d / "data" / "chaos.cfg").write_text("on=0\n")
    (d / "data" / "twitch_controls.cfg").write_text(
        "Enabled=1\n"
        f"OAuthToken={TOKEN}\n"
        f"ClientId={CLIENT_ID}\n"
        "BroadcasterUserId=424242\n"
        "MappingCount=1\n"
        "Reward1=Reverse My Controls\n"
        "Effect1=JoystickReversal\n"
        f"EventsubUrl=ws://127.0.0.1:{ws_port}/ws\n"
        f"HelixUrl=http://127.0.0.1:{http_port}/helix/eventsub/subscriptions\n"
    )
    return d


def main():
    print(f"work dir: {WORK}")
    shared = Shared()
    http_srv = make_http_server(shared)
    http_port = http_srv.server_address[1]
    ws_sock, ws_port = make_ws_server(shared, http_port, http_port)
    try:
        mods = make_mods(ws_port, http_port)
        out = WORK / "run"
        env = {**os.environ, "OUT": str(out), "MODS": str(mods), "MODS_ON": "all",
               "SIZE": "640x360", "MAD2_MENU": "0", "AT": "180,360"}
        r = subprocess.run([str(RUN), "twitch", "title", "7"], cwd=ROOT, env=env,
                           capture_output=True, text=True, timeout=60)
        if r.returncode != 0:
            raise RuntimeError(f"run_game failed: {r.stdout}\n{r.stderr}")
        log = (out / "twitch" / "log").read_text(errors="replace")
        if "CRASH" in log:
            raise RuntimeError("crash:\n" + log[:3000])
        required = [
            "Twitch controls: session established",
            "Twitch controls: subscription created (HTTP 202)",
            "Twitch controls: Reward 'reverse my controls' -> Effect 'JoystickReversal'",
            "Twitch controls: Twitch requested a reconnect",
            "Twitch controls: Reward 'Reverse My Controls' -> Effect 'JoystickReversal'",
            "Chaos: Reversed Controls",
        ]
        for s in required:
            if s not in log:
                raise AssertionError(f"missing from log: {s!r}\n{log[-5000:]}")
        if log.count("subscription created (HTTP 202)") < 2:
            raise AssertionError("subscription was not recreated on reconnect:\n" + log[-4000:])
        if TOKEN in log or CLIENT_ID in log:
            raise AssertionError("credential appeared in game log")
        time.sleep(0.5)
        with shared.lock:
            conns = list(shared.ws_connections)
            reqs = list(shared.http_requests)
        if len(conns) < 2:
            raise AssertionError(f"expected >=2 ws connections, got {conns}")
        if any("error" in c for c in conns):
            raise AssertionError(f"ws server error: {[c for c in conns if 'error' in c]}")
        # verify handshake request paths
        for c in conns[:2]:
            if not c["request_line"].startswith("GET /ws HTTP/1.1"):
                raise AssertionError(f"unexpected ws request line: {c['request_line']}")
            if c["headers"].get("sec-websocket-version") != "13":
                raise AssertionError("bad Sec-WebSocket-Version")
        if len(reqs) < 2:
            raise AssertionError(f"expected >=2 helix requests, got {len(reqs)}")
        session_ids = set()
        for rq in reqs[:2]:
            if rq["path"] != "/helix/eventsub/subscriptions":
                raise AssertionError(f"unexpected helix path: {rq['path']}")
            if rq["headers"].get("authorization") != "Bearer " + TOKEN:
                raise AssertionError("missing/wrong Authorization header")
            if rq["headers"].get("client-id") != CLIENT_ID:
                raise AssertionError("missing/wrong Client-Id header")
            if rq["headers"].get("content-type") != "application/json":
                raise AssertionError("missing/wrong Content-Type header")
            j = rq["json"]
            if j.get("type") != "channel.channel_points_custom_reward_redemption.add":
                raise AssertionError(f"wrong subscription type: {j}")
            if str(j.get("version")) != "1":
                raise AssertionError(f"wrong subscription version: {j}")
            if j.get("condition", {}).get("broadcaster_user_id") != "424242":
                raise AssertionError(f"wrong condition: {j}")
            if j.get("transport", {}).get("method") != "websocket":
                raise AssertionError(f"wrong transport: {j}")
            session_ids.add(j.get("transport", {}).get("session_id"))
        if not {"sess-1", "sess-2"}.issubset(session_ids):
            raise AssertionError(f"session ids not subscribed: {session_ids}")
        print("ok: EventSub/Helix flow, reward->effect activation, reconnect+resubscribe, credential redaction "
              f"(ws={len(conns)}, http={len(reqs)})")
        print(f"TWITCH CONTROLS INTEGRATION TEST PASSED ({WORK})")
    finally:
        shared.stop.set()
        try:
            ws_sock.close()
        except OSError:
            pass
        http_srv.shutdown()
        http_srv.server_close()


if __name__ == "__main__":
    try:
        main()
    except Exception:
        print(f"test artifacts kept in {WORK}")
        raise
    else:
        shutil.rmtree(WORK, ignore_errors=True)
