#!/usr/bin/env python3
"""Headless check for item 10.2: Twitch chat overlay end-to-end.

Runs a local mock IRC server on 127.0.0.1, starts the retail recomp on the title
screen with a scratch mods folder (twitch_chat.lua + settings.lua + config +
PNG/GIF emotes), verifies the IRC handshake/PING/PONG/PRIVMSG/RECONNECT flow
from the log and server capture, and checks the rendered frame for the chat
header, message colors and inline PNG/GIF emotes."""
import os, re, shutil, socket, sys, tempfile, threading, time
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent.parent
RUN = ROOT / "tools" / "test" / "run_game.sh"
WORK = Path(tempfile.mkdtemp(prefix="mad2-twitch-"))

class MockIRC:
    def __init__(self):
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.sock.bind(("127.0.0.1", 0))
        self.sock.listen(5)
        self.port = self.sock.getsockname()[1]
        self.stop = threading.Event()
        self.conns = []
        self.lock = threading.Lock()
        self.thread = threading.Thread(target=self._accept, daemon=True)
        self.thread.start()

    def _accept(self):
        self.sock.settimeout(0.2)
        while not self.stop.is_set():
            try:
                c, _ = self.sock.accept()
            except socket.timeout:
                continue
            except OSError:
                break
            with self.lock:
                idx = len(self.conns)
                rec = {"data": b"", "join": None, "reconnect_sent": False, "joined": False}
                self.conns.append(rec)
            threading.Thread(target=self._handle, args=(c, idx, rec), daemon=True).start()

    def _handle(self, c, idx, rec):
        c.settimeout(0.05)
        buf = b""
        t_join = None
        while not self.stop.is_set():
            try:
                data = c.recv(4096)
                if data:
                    rec["data"] += data
                    buf += data
                    while b"\n" in buf:
                        line, buf = buf.split(b"\n", 1)
                        if line.rstrip(b"\r").startswith(b"JOIN #") and t_join is None:
                            t_join = time.time()
                            rec["join"] = time.time()
                            c.sendall(b"PING :tmi.twitch.tv\r\n")
                            if idx == 0:
                                c.sendall(b":alice!alice@alice.tmi.twitch.tv PRIVMSG #testchan :Kappa hello\r\n")
                                c.sendall(b":bob!bob@bob.tmi.twitch.tv PRIVMSG #testchan :PogChamp\r\n")
                            else:
                                c.sendall(b":carol!carol@carol.tmi.twitch.tv PRIVMSG #testchan :Kappa again\r\n")
                else:
                    break
            except socket.timeout:
                pass
            except OSError:
                break
            if t_join is not None:
                if idx == 0 and not rec["reconnect_sent"] and time.time() - t_join > 0.35:
                    rec["reconnect_sent"] = True
                    try:
                        c.sendall(b":tmi.twitch.tv RECONNECT\r\n")
                    except OSError:
                        break
                if idx > 0 and time.time() - t_join > 3:
                    break
        try:
            c.close()
        except OSError:
            pass

    def captured(self):
        with self.lock:
            return [dict(c, data=bytes(c["data"])) for c in self.conns]

    def close(self):
        self.stop.set()
        try:
            self.sock.close()
        except OSError:
            pass

def write_file(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text)

def make_mods(port):
    d = WORK / "mods"
    (d / "data" / "emotes").mkdir(parents=True, exist_ok=True)
    (d / "lib").mkdir(parents=True, exist_ok=True)
    shutil.copy(ROOT / "mods" / "twitch_chat.lua", d / "twitch_chat.lua")
    shutil.copy(ROOT / "mods" / "lib" / "settings.lua", d / "lib" / "settings.lua")
    write_file(d / "data" / "twitch_chat.cfg",
        f"channel=testchan\nemotes_dir=emotes\nmax_messages=15\nfont_size=16\nwidth=350\n"
        f"margin_right=20\nmargin_top=20\nemote_size=16\nmessage_lifetime_seconds=120\n"
        f"host=127.0.0.1\nport={port}\n")
    png = Image.new("RGBA", (16, 16), (255, 0, 255, 255))
    png.save(d / "data" / "emotes" / "Kappa.png")
    f1 = Image.new("RGBA", (16, 16), (0, 255, 0, 255))
    f2 = Image.new("RGBA", (16, 16), (255, 128, 0, 255))
    f1.save(d / "data" / "emotes" / "PogChamp.gif", save_all=True, append_images=[f2],
            duration=[100, 10000], loop=0, disposal=2)
    return d

def main():
    print(f"work dir: {WORK}")
    irc = MockIRC()
    try:
        mods = make_mods(irc.port)
        out = WORK / "run"
        env = {**os.environ, "OUT": str(out), "MODS": str(mods), "MODS_ON": "all",
               "SIZE": "640x360", "MAD2_MENU": "0", "AT": "180,360"}
        import subprocess
        r = subprocess.run([str(RUN), "chat", "title", "5"], cwd=ROOT, env=env,
                           capture_output=True, text=True, timeout=60)
        if r.returncode != 0:
            raise RuntimeError(f"run_game failed: {r.stdout}\n{r.stderr}")
        log = (out / "chat" / "log").read_text(errors="replace")
        if "CRASH" in log:
            raise RuntimeError("crash:\n" + log[:2500])
        for s in [
            "Twitch chat: channel='testchan'",
            "Twitch chat: connected and joined #testchan as justinfan",
            "Twitch chat: alice: Kappa hello",
            "Twitch chat: bob: PogChamp",
            "Twitch chat: Twitch requested a reconnect",
            "Twitch chat: * Reconnecting (requested by Twitch)...",
            "Twitch chat: * Connecting to #testchan...",
            "Twitch chat: * Connected to #testchan",
            "Twitch chat: carol: Kappa again",
        ]:
            if s not in log:
                raise AssertionError(f"missing from log: {s!r}\n{log[-4000:]}")
        if log.count("connected and joined #testchan as justinfan") < 2:
            raise AssertionError("did not reconnect after Twitch RECONNECT:\n" + log[-4000:])
        time.sleep(0.5)
        conns = irc.captured()
        if len(conns) < 2:
            raise AssertionError(f"expected >=2 IRC connections, got {len(conns)}")
        all_data = b"".join(c["data"] for c in conns)
        for token in [b"PASS oauth:justinfan\r\n", b"NICK justinfan", b"JOIN #testchan\r\n", b"PONG :tmi.twitch.tv\r\n"]:
            if token not in all_data:
                raise AssertionError(f"server did not receive {token!r}; got {all_data[:500]!r}")
        if len(re.findall(rb"NICK justinfan", all_data)) < 2:
            raise AssertionError("NICK was not sent again on reconnect")

        shots = sorted((out / "chat" / "shots").glob("bb-dump-*.ppm"))
        if not shots:
            raise AssertionError("no screenshots produced")
        im = Image.open(shots[-1]).convert("RGB")
        px = list(im.getdata())
        w, h = im.size
        if (w, h) != (640, 360):
            raise AssertionError(f"unexpected screenshot size {w}x{h}")
        def count(pred):
            n = 0
            for y in range(20, 240):
                row = y * w
                for x in range(270, 620):
                    r, g, b = px[row + x]
                    if pred(r, g, b):
                        n += 1
            return n
        magenta = count(lambda r, g, b: r > 240 and g < 15 and b > 240)
        gif_col = count(lambda r, g, b: (g > 240 and r < 15 and b < 15) or (r > 240 and 120 < g < 136 and b < 15))
        purple = count(lambda r, g, b: 160 <= r <= 178 and 104 <= g <= 120 and b > 245)
        gold = count(lambda r, g, b: r > 245 and 206 <= g <= 224 and b < 15)
        if magenta < 100:
            raise AssertionError(f"PNG emote magenta pixels missing: {magenta}")
        if gif_col < 100:
            raise AssertionError(f"GIF emote green/orange pixels missing: {gif_col}")
        if purple < 20:
            raise AssertionError(f"Twitch purple header/prefix pixels missing: {purple}")
        if gold < 20:
            raise AssertionError(f"system-message gold pixels missing: {gold}")
        print(f"ok: IRC flow, reconnect, PNG/GIF emotes and overlay pixels "
              f"(magenta={magenta} gif={gif_col} purple={purple} gold={gold}, shots={len(shots)})")
        print(f"TWITCH CHAT INTEGRATION TEST PASSED ({WORK})")
    finally:
        irc.close()

if __name__ == "__main__":
    try:
        main()
    except Exception:
        print(f"test artifacts kept in {WORK}")
        raise
    else:
        shutil.rmtree(WORK, ignore_errors=True)
