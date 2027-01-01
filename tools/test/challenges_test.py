#!/usr/bin/env python3
"""Headless integration checks for the emulator/standalone challenges (item 10.1) and their
achievement unlocks (item 10.9).

Uses a synthetic 32-bit libretro mock core (tools/test/mock_libretro.c) and scratch mods/saves;
no commercial ROM, BIOS, libretro core, save or mod config of the player is touched.
Covers the native libretro bridge (software RGB565/XRGB8888/0RGB1555 frames, input, RAM, pulse R,
hardware OpenGL FBO readback, missing files/BIOS, cleanup), the Chaos Mode challenge lifecycle
(NES/FDS/N64 features, key hotkeys, raw input, input blocking, full-frame pictures, clearing,
switching, two independent engines), the five standalone challenges (pixels, switching, quit
combo) and the eight challenge achievements (ids, first-activation unlock, idempotency,
persistence, native unchanged, live disable/reload/failed reload and absent-mod save lines).
Runs the retail recomp on the title screen through tools/test/run_game.sh (needs gamescope)."""
import ctypes, glob, os, re, shutil, subprocess, sys, tempfile, threading, time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
RUN = ROOT / "tools" / "test" / "run_game.sh"
WORK = Path(tempfile.mkdtemp(prefix="mad2-challenges-"))

# effect id -> (achievement id, effect display name, achievement display name)
CHALLENGES = [
    ("NesChallenge", "challenges.nes", "Super Mario Bros. Challenge", "Emulator: Super Mario Bros."),
    ("NesLostLevelsChallenge", "challenges.nes_lost_levels", "Super Mario Bros: The Lost Levels Challenge", "Emulator: Lost Levels"),
    ("N64Sm64Challenge", "challenges.n64_sm64", "Super Mario 64 (N64, Emulated) Challenge", "Emulator: Super Mario 64"),
    ("PongChallenge", "challenges.pong", "Pong Challenge", "Pong Challenge"),
    ("SnakeChallenge", "challenges.snake", "Snake Challenge", "Snake Challenge"),
    ("TetraminosChallenge", "challenges.tetraminos", "Tetraminos Challenge", "Tetraminos Challenge"),
    ("ChessChallenge", "challenges.chess", "Chess Challenge", "Chess Challenge"),
    ("MinesweeperChallenge", "challenges.minesweeper", "Minesweeper Challenge", "Minesweeper Challenge"),
]
BY_EFFECT = {c[0]: c for c in CHALLENGES}
ACH_IDS = [c[1] for c in CHALLENGES]
EFFECT_IDS = [c[0] for c in CHALLENGES]
NATIVE_COUNT = len(re.findall(r"^[AM]\(", (ROOT / "source" / "runtime" / "native_achlist.h").read_text(), re.M))

def say(*a):
    print(*a, flush=True)

def write_file(path, text):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    if isinstance(text, (bytes, bytearray)):
        path.write_bytes(text)
    else:
        path.write_text(text)

def read_ppm(path):
    data = Path(path).read_bytes()
    toks, i = [], 0
    while len(toks) < 4:
        while i < len(data) and data[i] in b" \t\r\n":
            i += 1
        if i < len(data) and data[i:i + 1] == b"#":
            while i < len(data) and data[i] not in b"\r\n":
                i += 1
            continue
        j = i
        while i < len(data) and data[i] not in b" \t\r\n":
            i += 1
        toks.append(data[j:i])
    if toks[0] != b"P6":
        raise AssertionError(f"not a binary PPM: {path}")
    w, h, maxv = int(toks[1]), int(toks[2]), int(toks[3])
    if maxv != 255:
        raise AssertionError(f"bad maxval {maxv} in {path}")
    i += 1  # the writer emits exactly one whitespace byte after the maxval
    body = data[i:i + w * h * 3]
    if len(body) != w * h * 3:
        raise AssertionError(f"short PPM body in {path}: {len(body)} != {w * h * 3}")
    return w, h, body

class PPM:
    def __init__(self, path):
        self.path = Path(path)
        self.w, self.h, self.body = read_ppm(path)
    def pixel(self, x, y):
        o = (int(y) * self.w + int(x)) * 3
        return (self.body[o], self.body[o + 1], self.body[o + 2])
    def near(self, x, y, rgb, tol=2):
        p = self.pixel(x, y)
        return all(abs(p[i] - rgb[i]) <= tol for i in range(3))

def find_display(marker):
    for p in glob.glob("/proc/[0-9]*/environ"):
        try:
            env = dict(x.split(b"=", 1) for x in Path(p).read_bytes().split(b"\0") if b"=" in x)
            cmd = Path(p[:-7] + "cmdline").read_bytes()
        except Exception:
            continue
        if b"mad2-retail" in cmd and marker.encode() in env.get(b"MAD2_SAVE_DIR", b"") + b"/":
            d = env.get(b"DISPLAY", b"").decode()
            if d:
                return d
    return None

def run_actions(marker, actions):
    t_start = time.time()
    disp = None
    while time.time() - t_start < 30 and not disp:
        disp = find_display(marker)
        if not disp:
            time.sleep(0.1)
    if not disp:
        return
    t0 = time.time()
    d = None
    xt = x11 = None
    if any(a[1] == "click" for a in actions):
        x11 = ctypes.CDLL("libX11.so.6"); xt = ctypes.CDLL("libXtst.so.6")
        x11.XOpenDisplay.restype = ctypes.c_void_p
        d = ctypes.c_void_p(x11.XOpenDisplay(disp.encode()))
        if not d.value:
            return
    def click(x, y):
        xt.XTestFakeMotionEvent(d, -1, x, y, 0); x11.XFlush(d); time.sleep(0.1)
        xt.XTestFakeButtonEvent(d, 1, 1, 0); x11.XFlush(d); time.sleep(0.08)
        xt.XTestFakeButtonEvent(d, 1, 0, 0); x11.XFlush(d)
    for act in actions:
        delay = t0 + act[0] - time.time()
        if delay > 0:
            time.sleep(delay)
        if act[1] == "click":
            click(act[2], act[3])
        elif act[1] == "write":
            write_file(act[2], act[3])

def run_writer_timer(actions, t0):
    for act in actions:
        delay = t0 + act[0] / 1000.0 - time.time()
        if delay > 0:
            time.sleep(delay)
        write_file(act[2], act[3])

def run_game(name, secs, mods, extra=None, saves=None, menu_actions=None, writer_actions=None):
    out = WORK
    env = {**os.environ}
    for k in list(env):
        if k.startswith("MOCK_LR_") or k in ("AT", "KEYS", "PADS", "SAVES", "MODS", "MODS_ON", "OUT",
                "SIZE", "MAD2_KEY_SCRIPT", "MAD2_PAD_SCRIPT", "MAD2_D3D_DUMP_BB", "MAD2_D3D_DUMP_BB_DIR",
                "MAD2_D3D_DUMP_BB_AT", "MAD2_MENU", "MAD2_MENU_OPEN", "MAD2_MENU_PAGE", "MAD2_SND_OFF"):
            env.pop(k, None)
    env.update({"OUT": str(out), "MODS": str(mods), "MODS_ON": "all", "SIZE": "640x360"})
    if saves is not None:
        env["SAVES"] = str(saves)
    if menu_actions is not None:
        env["MAD2_MENU_OPEN"] = "1"
        env["SIZE"] = "1280x720"
    if extra:
        env.update({k: str(v) for k, v in extra.items()})
    marker = str(out / name / "saves")
    if menu_actions:
        threading.Thread(target=run_actions, args=(marker, menu_actions), daemon=True).start()
    if writer_actions:
        threading.Thread(target=run_writer_timer, args=(writer_actions, time.time()), daemon=True).start()
    r = subprocess.run([str(RUN), name, "title", str(secs)], cwd=ROOT, env=env,
                       capture_output=True, text=True, timeout=secs + 60)
    if r.returncode != 0:
        raise RuntimeError(f"run_game failed: {r.stdout}\n{r.stderr}")
    log = (out / name / "log").read_text(errors="replace")
    if "CRASH" in log:
        raise RuntimeError(f"crash in {name}:\n" + log[-3000:])
    return out / name, log

def need(log, *subs):
    for s in subs:
        if s not in log:
            raise AssertionError(f"missing from log: {s!r}\n--- tail ---\n{log[-5000:]}")

def forbid(log, *subs):
    for s in subs:
        if s in log:
            raise AssertionError(f"unexpected in log: {s!r}")

def count(log, s):
    return log.count(s)

def need_count(log, s, n):
    c = log.count(s)
    if c != n:
        raise AssertionError(f"expected {n} of {s!r}, got {c}")

def challenge_lines(text):
    return {m.group(1): m.group(0) for m in re.finditer(r"^(challenges\.[a-z0-9_]+)\t[^\n]*$", text, re.M)}

def save_text(run):
    p = Path(run) / "saves" / "achievements.txt"
    return p.read_text() if p.exists() else ""

def need_ach_line(text, ach_id):
    m = re.search(r"^" + re.escape(ach_id) + r"\t(\d+)\t(\d+)\t(\d+)\t(\d+)$", text, re.M)
    if not m:
        raise AssertionError(f"no save line for {ach_id}:\n{text}")
    if int(m.group(1)) <= 0:
        raise AssertionError(f"timestamp for {ach_id} is zero:\n{text}")
    return m

def forbid_ach_line(text, ach_id):
    if re.search(r"^" + re.escape(ach_id) + r"\t", text, re.M):
        raise AssertionError(f"unexpected save line for {ach_id}:\n{text}")

MOCK = None

def build_mock():
    global MOCK
    out = WORK / "mock_libretro.so"
    r = subprocess.run(["gcc", "-m32", "-shared", "-fPIC", "-O2", "-Wall", "-Wextra", "-o", str(out),
                        str(ROOT / "tools" / "test" / "mock_libretro.c")],
                       capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError("mock core compile failed:\n" + r.stderr)
    MOCK = out
    return out

def make_mods(name, cfg=None, chaos=True, challenges=True, probe=None, bios=True, core_nes=True,
              core_n64=True, rom_nes=True, rom_fds=True, rom_n64=True, n64_core=True):
    d = WORK / name
    for sub in ("data", "lib", "nescore", "n64core", "nesbios"):
        (d / sub).mkdir(parents=True, exist_ok=True)
    if chaos:
        shutil.copy(ROOT / "mods" / "chaos.lua", d / "chaos.lua")
    if challenges:
        shutil.copy(ROOT / "mods" / "challenges.lua", d / "challenges.lua")
    for f in (ROOT / "mods" / "lib").glob("*.lua"):
        shutil.copy(f, d / "lib" / f.name)
    if core_nes:
        shutil.copy(MOCK, d / "nescore" / "fceumm_libretro.so")
    if core_n64 and n64_core:
        shutil.copy(MOCK, d / "n64core" / "mupen64plus_next_libretro.so")
    if rom_nes:
        write_file(d / "nescore" / "smb1.nes", b"NES\x1a" + b"\0" * 16)
    if rom_fds:
        write_file(d / "nescore" / "smb2j.fds", b"FDS\x1a" + b"\0" * 16)
    if bios:
        write_file(d / "nescore" / "disksys.rom", b"BIOS" + b"\0" * 12)
    if rom_n64:
        write_file(d / "n64core" / "sm64.z64", b"\x80\x37\x12\x40" + b"\0" * 16)
    text = "on=0\nhud=0\n"
    for k, v in (cfg or {}).items():
        if isinstance(v, bool):
            v = "1" if v else "0"
        text += f"{k}={v}\n"
    write_file(d / "data" / "chaos.cfg", text)
    if probe:
        write_file(d / "zzprobe.lua", probe)
    return d

def make_probe(init_code="", frame_code=""):
    ach_table = ", ".join(f'{e} = "{a}"' for e, a, _, _ in CHALLENGES)
    return f'''local mod = {{ id = "zzprobe", name = "ZZ Probe", version = "1.0" }}
local function log(s) modloader.log("zzprobe: " .. tostring(s)) end
local frame = 0
local seen = {{}}
local ACH = {{ {ach_table} }}
local function ach(id)
  local ok, a = pcall(achievements.get, id)
  if not ok then log("ach " .. id .. " err=" .. tostring(a)); return end
  log("ach " .. id .. " unlocked=" .. tostring(a.unlocked) .. " name=" .. tostring(a.name) .. " points=" .. tostring(a.points))
end
local function emit(id)
  local r = modloader.emit("effects.trigger", id, "probe")
  log("emit " .. id .. " result=" .. tostring(r))
  return r
end
local function padlog(tag)
  local r, o = input.gamepad(0), input.overridden_gamepad(0)
  local rb, rlx, rly, ob, olx, oly = 0, 0, 0, 0, 0, 0
  if r then rb = tonumber(r.buttons) or 0; rlx = tonumber(r.thumb_lx) or 0; rly = tonumber(r.thumb_ly) or 0 end
  if o then ob = tonumber(o.buttons) or 0; olx = tonumber(o.thumb_lx) or 0; oly = tonumber(o.thumb_ly) or 0 end
  log(string.format("pad %s raw_btn=0x%04x raw_lx=%d raw_ly=%d over_btn=0x%04x over_lx=%d over_ly=%d",
      tag, rb, rlx, rly, ob, olx, oly))
end
local function marker(name)
  local f = io.open(modloader.data_path(name), "r")
  if not f then return false end
  f:close(); return true
end
local function step(name)
  if seen[name] or not marker(name) then return false end
  seen[name] = true
  log("marker " .. name)
  return true
end
function mod.init()
{init_code}
end
function mod.on_frame(dt)
  frame = frame + 1
{frame_code}
end
function mod.on_unload() log("unload") end
return mod
'''

def init_ach_all():
    return "\n".join(f'  ach("{a}")' for a in ACH_IDS)

# ---- raw native libretro bridge checks ------------------------------------------------------
LRPROBE = r'''local mod = { id = "lrprobe", name = "LR Probe", version = "1.0" }
local function log(s) modloader.log("lrprobe: " .. tostring(s)) end
local kept = nil
local function pix(px, w, h, x, y)
  local o = (y * w + x) * 4 + 1
  return string.format("B=%d G=%d R=%d A=%d", px:byte(o), px:byte(o + 1), px:byte(o + 2), px:byte(o + 3))
end
function mod.init()
  log("platform=" .. tostring(libretro.platform()) .. " available=" .. tostring(libretro.available()))
  local vars = {
    ["mupen64plus-rdp-plugin"] = "test-rdp", ["mupen64plus-cpucore"] = "test-cpu",
    ["mupen64plus-rsp-plugin"] = "test-rsp", ["mupen64plus-astick-deadzone"] = "7",
    ["mupen64plus-astick-sensitivity"] = "42", ["mupen64plus-EnableTextureCache"] = "tc",
    ["mupen64plus-EnableLODEmulation"] = "lod", ["mupen64plus-EnableShadersStorage"] = "ss",
    ["mupen64plus-txFilterIgnoreBG"] = "bg", ["mupen64plus-MaxTxCacheSize"] = "1234",
  }
  local id, err = libretro.open { core = "nescore/fceumm_libretro.so", system_dir = "nescore",
    save_dir = "nescore", hardware_render = false, variables = vars }
  log("open id=" .. tostring(id) .. " err=" .. tostring(err))
  if not id then return end
  local ok, lerr = libretro.load_game(id, "nescore/smb1.nes")
  log("load ok=" .. tostring(ok) .. " err=" .. tostring(lerr))
  local info = libretro.info(id)
  log(string.format("info game=%s %dx%d base=%dx%d fmt=%d hw=%s/%s fps=%.1f sr=%.1f name=%s ver=%s sys=%s sav=%s",
    tostring(info.game_loaded), info.width, info.height, info.base_width, info.base_height, info.pixel_format,
    tostring(info.hardware_render), tostring(info.hardware_negotiated), info.fps, info.sample_rate,
    info.core_name, info.core_version, info.system_dir, info.save_dir))
  log("mem=" .. libretro.memory_size(id, 2) .. " rtc=" .. libretro.memory_size(id, 1))
  log("ram write=" .. tostring(libretro.write_u8(id, 0x075f, 7, 2)) .. " read=" .. tostring(libretro.read_u8(id, 0x075f, 2)))
  log("ram oob read=" .. tostring(libretro.read_u8(id, 999999, 2)) .. " write=" .. tostring(libretro.write_u8(id, 999999, 1, 2)))
  libretro.write(id, 0x075f, string.char(1, 2, 3), 2)
  local blk = libretro.read(id, 0x075f, 2, 2)
  log("ram block=" .. #blk .. ":" .. blk:byte(1) .. "," .. blk:byte(2))
  log("run1=" .. tostring(libretro.run(id, { buttons = 0, lx = 0, ly = 0, rx = 0, ry = 0 })))
  local w, h, px = libretro.frame(id)
  log("frame1 " .. tostring(w) .. "x" .. tostring(h) .. " bytes=" .. (px and #px or -1))
  log("frame1 top " .. pix(px, w, h, 10, 10) .. " bottom " .. pix(px, w, h, 10, h - 10))
  log("run2=" .. tostring(libretro.run(id, { buttons = 0x100, lx = 0, ly = 0, rx = 0, ry = 0 })))
  log("run3=" .. tostring(libretro.run(id, { buttons = 0x1ff, lx = 0, ly = 0, rx = 0, ry = 0 })))
  log("run4=" .. tostring(libretro.run(id, { buttons = 0, lx = 0, ly = 0, rx = 0, ry = 0, pulse_r = true })))
  log("run5=" .. tostring(libretro.run(id, { buttons = 0, lx = 0, ly = 0, rx = 0, ry = 0, pulse_r = false })))
  log("run6=" .. tostring(libretro.run(id, { buttons = 0, lx = 0, ly = 0, rx = 0, ry = 0 })))
  local w2, h2, px2 = libretro.frame(id)
  log("frame6 top " .. pix(px2, w2, h2, 10, 10) .. " bottom " .. pix(px2, w2, h2, 10, h2 - 10))
  log("serial=" .. tostring(libretro.info(id).frame_serial))
  log("reset=" .. tostring(libretro.reset(id)) .. " ram0=" .. tostring(libretro.read_u8(id, 0x075f, 2)))
  log("unload=" .. tostring(libretro.unload_game(id)) .. " loaded=" .. tostring(libretro.info(id).game_loaded))
  log("reload=" .. tostring(libretro.load_game(id, "nescore/smb1.nes")))
  log("close=" .. tostring(libretro.close(id)))
  local i2, e2 = libretro.info(id)
  log("after close info=" .. tostring(i2) .. " err=" .. tostring(e2))
  local bad, berr = libretro.open { core = "nescore/missing.so", system_dir = "nescore" }
  log("missing core id=" .. tostring(bad) .. " err=" .. tostring(berr))
  local nf, nerr = libretro.open { core = "data/notcore.so", system_dir = "nescore" }
  log("notcore id=" .. tostring(nf) .. " err=" .. tostring(nerr))
  local id3 = libretro.open { core = "nescore/fceumm_libretro.so", system_dir = "nescore", save_dir = "nescore" }
  local bok, berr2 = libretro.load_game(id3, "nescore/missing.nes")
  log("missing rom id=" .. tostring(id3) .. " load=" .. tostring(bok) .. " err=" .. tostring(berr2))
  if id3 then libretro.close(id3) end
  -- Leave an engine open so the runtime's owner cleanup on mod unload can be checked.
  kept = libretro.open { core = "nescore/fceumm_libretro.so", system_dir = "nescore", save_dir = "nescore" }
  local kok = kept and libretro.load_game(kept, "nescore/smb1.nes")
  log("kept=" .. tostring(kept) .. " loaded=" .. tostring(kok))
end
function mod.on_unload() log("unload kept=" .. tostring(kept)); kept = nil end
return mod
'''

LRFAIL = r'''local mod = { id = "lrprobe", name = "LR Fail Probe", version = "1.0" }
local function log(s) modloader.log("lrprobe: " .. tostring(s)) end
function mod.init()
  local id = libretro.open { core = "nescore/fceumm_libretro.so", system_dir = "nescore" }
  local ok, err = libretro.load_game(id, "nescore/smb1.nes")
  log("fail_load ok=" .. tostring(ok) .. " err=" .. tostring(err) .. " loaded=" .. tostring(libretro.info(id).game_loaded))
  log("close=" .. tostring(libretro.close(id)))
end
return mod
'''

LRBIOS = r'''local mod = { id = "lrprobe", name = "LR Bios Probe", version = "1.0" }
local function log(s) modloader.log("lrprobe: " .. tostring(s)) end
function mod.init()
  local id = libretro.open { core = "nescore/fceumm_libretro.so", system_dir = "nesbios", save_dir = "nesbios" }
  local ok, err = libretro.load_game(id, "nescore/smb2j.fds")
  log("bios_missing ok=" .. tostring(ok) .. " err=" .. tostring(err))
  local p = modloader.mods_dir() .. "/nesbios/disksys.rom"
  local f = assert(io.open(p, "wb")); f:write("BIOS"); f:close()
  local ok2, err2 = libretro.load_game(id, "nescore/smb2j.fds")
  log("bios_present ok=" .. tostring(ok2) .. " err=" .. tostring(err2))
  log("close=" .. tostring(libretro.close(id)))
end
return mod
'''

LRHW = r'''local mod = { id = "lrprobe", name = "LR HW Probe", version = "1.0" }
local function log(s) modloader.log("lrprobe: " .. tostring(s)) end
local frame = 0
local function pix(px, w, x, y)
  local o = (y * w + x) * 4 + 1
  return string.format("B=%d G=%d R=%d A=%d", px:byte(o), px:byte(o + 1), px:byte(o + 2), px:byte(o + 3))
end
function mod.on_frame(dt)
  frame = frame + 1
  if frame ~= 60 then return end
  local vars = {
    ["mupen64plus-rdp-plugin"] = "gliden64", ["mupen64plus-cpucore"] = "dynamic_recompiler",
    ["mupen64plus-rsp-plugin"] = "hle", ["mupen64plus-astick-deadzone"] = "15",
    ["mupen64plus-astick-sensitivity"] = "100", ["mupen64plus-EnableTextureCache"] = "True",
    ["mupen64plus-EnableLODEmulation"] = "True", ["mupen64plus-EnableShadersStorage"] = "True",
    ["mupen64plus-txFilterIgnoreBG"] = "True", ["mupen64plus-MaxTxCacheSize"] = "8000",
  }
  local id, err = libretro.open { core = "n64core/mupen64plus_next_libretro.so", system_dir = "n64core",
    save_dir = "n64core", hardware_render = true, variables = vars }
  log("hw open id=" .. tostring(id) .. " err=" .. tostring(err))
  if id then
    local ok, lerr = libretro.load_game(id, "n64core/sm64.z64")
    log("hw load ok=" .. tostring(ok) .. " err=" .. tostring(lerr))
    if ok then
      libretro.run(id, { buttons = 0, lx = 0, ly = 0, rx = 0, ry = 0 })
      local info = libretro.info(id)
      log(string.format("hw info %dx%d hw=%s/%s fmt=%d serial=%d", info.width, info.height,
        tostring(info.hardware_render), tostring(info.hardware_negotiated), info.pixel_format, info.frame_serial))
      local w, h, px = libretro.frame(id)
      log("hw top " .. pix(px, w, 10, 10) .. " bottom " .. pix(px, w, 10, h - 10))
    end
    log("hw close=" .. tostring(libretro.close(id)))
  end
  local id2, err2 = libretro.open { core = "n64core/mupen64plus_next_libretro.so", system_dir = "n64core",
    save_dir = "n64core", hardware_render = false }
  log("hwdeny open id=" .. tostring(id2) .. " err=" .. tostring(err2))
  if id2 then
    local ok2, lerr2 = libretro.load_game(id2, "n64core/sm64.z64")
    log("hwdeny load ok=" .. tostring(ok2) .. " err=" .. tostring(lerr2) .. " loaded=" .. tostring(libretro.info(id2).game_loaded))
    log("hwdeny close=" .. tostring(libretro.close(id2)))
  end
end
return mod
'''

LRHWTYPE = r'''local mod = { id = "lrprobe", name = "LR HW Type Probe", version = "1.0" }
local function log(s) modloader.log("lrprobe: " .. tostring(s)) end
local frame = 0
function mod.on_frame(dt)
  frame = frame + 1
  if frame ~= 60 then return end
  local id = libretro.open { core = "n64core/mupen64plus_next_libretro.so", system_dir = "n64core",
    save_dir = "n64core", hardware_render = true }
  local ok, err = libretro.load_game(id, "n64core/sm64.z64")
  log("hwtype load ok=" .. tostring(ok) .. " err=" .. tostring(err))
  libretro.close(id)
end
return mod
'''

BADLR = r'''local mod = { id = "aabad", name = "Bad LR", version = "1.0" }
modloader.log("aabad: opening then failing")
libretro.open { core = "nescore/fceumm_libretro.so", system_dir = "nescore" }
error("intentional rollback test")
return mod
'''

def test_libretro():
    # Main raw bridge run: vars, conversion, input, RAM, pulse, reset, missing files, unload cleanup
    mods = make_mods("lr_mods", chaos=False, challenges=False)
    write_file(mods / "lrprobe.lua", LRPROBE)
    write_file(mods / "aabad.lua", BADLR)
    write_file(mods / "data" / "notcore.so", "not a shared object")
    extra = {
        "MAD2_MENU": "0", "MAD2_SND_OFF": "1", "MOCK_LR_LOG_RAM": "1", "MOCK_LR_LOG_VARS": "1",
        "MOCK_LR_AUDIO": "1", "MOCK_LR_STRIPES": "1", "MOCK_LR_COLOR_TOP": "FF0000",
        "MOCK_LR_COLOR_BOTTOM": "0000FF", "MOCK_LR_SWITCH_FRAME": "6", "MOCK_LR_COLOR_TOP2": "00FF00",
        "MOCK_LR_NEED_FULLPATH": "0",
    }
    r, log = run_game("lr", 4, mods, extra=extra)
    need(log,
         "lrprobe: platform=linux available=true",
         "lrprobe: open id=", "lrprobe: load ok=true err=nil",
         "lrprobe: mem=2048 rtc=16",
         "lrprobe: ram write=true read=7",
         "lrprobe: ram block=2:1,2",
         "lrprobe: frame1 256x240 bytes=245760",
         "lrprobe: frame1 top B=0 G=0 R=255 A=255 bottom B=255 G=0 R=0 A=255",
         "lrprobe: frame6 top B=0 G=255 R=0 A=255 bottom B=255 G=0 R=0 A=255",
         "lrprobe: serial=6",
         "lrprobe: reset=true ram0=0",
         "lrprobe: unload=true loaded=false",
         "lrprobe: reload=true",
         "lrprobe: close=true",
         "lrprobe: after close info=nil",
         "lrprobe: missing core id=nil err=",
         "lrprobe: notcore id=nil err=",
         "lrprobe: missing rom id=", "load=false err=",
         "lrprobe: kept=", "loaded=true",
         "aabad: opening then failing", "aabad: run:")
    need(log,
         "mock-lr: load_game path=", "data=yes size=20",
         "mock-lr: system_dir=", "mock-lr: save_dir=",
         "mock-lr: can_dupe=1",
         "mock-lr: nes_mask=0x0000 A=0 B=0 SELECT=0 START=0 UP=0 DOWN=0 LEFT=0 RIGHT=0",
         "mock-lr: nes_mask=0x0100 A=1 B=0 SELECT=0 START=0 UP=0 DOWN=0 LEFT=0 RIGHT=0",
         "mock-lr: nes_mask=0x01ff A=1 B=1 SELECT=1 START=1 UP=1 DOWN=1 LEFT=1 RIGHT=1",
         "mock-lr: fds_r_pulse_seen=1",
         "mock-lr: reset",
         "mock-lr: unload_game")
    for k, v in [
        ("mupen64plus-rdp-plugin", "test-rdp"), ("mupen64plus-cpucore", "test-cpu"),
        ("mupen64plus-rsp-plugin", "test-rsp"), ("mupen64plus-astick-deadzone", "7"),
        ("mupen64plus-astick-sensitivity", "42"), ("mupen64plus-EnableTextureCache", "tc"),
        ("mupen64plus-EnableLODEmulation", "lod"), ("mupen64plus-EnableShadersStorage", "ss"),
        ("mupen64plus-txFilterIgnoreBG", "bg"), ("mupen64plus-MaxTxCacheSize", "1234")]:
        need(log, f"mock-lr: var {k}={v}")
    need_count(log, "mock-lr: fds_r_pulse_seen=1", 1)
    # bad mod rollback must have deinitialized its core before the successful probe loaded its own
    abad = log.index("aabad: opening then failing")
    if "deinit" not in log[abad:log.index("lrprobe: open id=")]:
        raise AssertionError("failed mod's libretro engine was not rolled back")
    say("ok 1: libretro bridge software/vars/input/RAM/pulse/reset/errors/rollback")

    # Fail-load message
    mods = make_mods("lrfail_mods", chaos=False, challenges=False)
    write_file(mods / "lrprobe.lua", LRFAIL)
    r, log = run_game("lrfail", 3, mods, extra={"MAD2_MENU": "0", "MAD2_SND_OFF": "1", "MOCK_LR_FAIL_LOAD": "1"})
    need(log, "mock-lr: load_game refused (MOCK_LR_FAIL_LOAD)",
         "lrprobe: fail_load ok=false err=core refused the game file (missing BIOS/firmware or unsupported format?) loaded=false",
         "lrprobe: close=true", "mock-lr: deinit")
    say("ok 2: libretro load failure error")

    # BIOS found via system_dir, missing then present
    mods = make_mods("lrbios_mods", chaos=False, challenges=False, bios=False)
    write_file(mods / "lrprobe.lua", LRBIOS)
    r, log = run_game("lrbios", 3, mods, extra={"MAD2_MENU": "0", "MAD2_SND_OFF": "1", "MOCK_LR_REQUIRE_BIOS": "1"})
    need(log, "mock-lr: load_game refused: missing", "/nesbios/disksys.rom",
         "lrprobe: bios_missing ok=false err=",
         "mock-lr: found bios ", "/nesbios/disksys.rom",
         "lrprobe: bios_present ok=true err=nil",
         "lrprobe: close=true")
    say("ok 3: system_dir + FDS BIOS missing/present")

    # Hardware OpenGL negotiation, FBO readback and clean refusal when hardware rendering is off
    mods = make_mods("lrhw_mods", chaos=False, challenges=False)
    write_file(mods / "lrprobe.lua", LRHW)
    extra = {"MAD2_MENU": "0", "MAD2_SND_OFF": "1", "MOCK_LR_LOG_VARS": "1", "MOCK_LR_HW": "1",
             "MOCK_LR_HW_REQUIRED": "1", "MOCK_LR_HW_TYPE": "1", "MOCK_LR_STRIPES": "1",
             "MOCK_LR_COLOR_TOP": "FF0000", "MOCK_LR_COLOR_BOTTOM": "0000FF"}
    r, log = run_game("lrhw", 4, mods, extra=extra)
    need(log, "mock-lr: hw_render requested type=1 accepted=1", "mock-lr: hw context_reset",
         "lrprobe: hw open id=", "lrprobe: hw load ok=true err=nil",
         "lrprobe: hw info 256x240 hw=true/true",
         "lrprobe: hw top B=0 G=0 R=255 A=255 bottom B=255 G=0 R=0 A=255",
         "lrprobe: hw close=true",
         "mock-lr: hw_render requested type=1 accepted=0",
         "lrprobe: hwdeny load ok=false err=core requested hardware rendering while hardware_render is off loaded=false",
         "lrprobe: hwdeny close=true")
    for k, v in [("mupen64plus-rdp-plugin", "gliden64"), ("mupen64plus-cpucore", "dynamic_recompiler"),
                 ("mupen64plus-rsp-plugin", "hle"), ("mupen64plus-astick-deadzone", "15"),
                 ("mupen64plus-astick-sensitivity", "100"), ("mupen64plus-EnableTextureCache", "True"),
                 ("mupen64plus-EnableLODEmulation", "True"), ("mupen64plus-EnableShadersStorage", "True"),
                 ("mupen64plus-txFilterIgnoreBG", "True"), ("mupen64plus-MaxTxCacheSize", "8000")]:
        need(log, f"mock-lr: var {k}={v}")
    say("ok 4: hardware renderer negotiation/FBO readback and refusal")

    # Unsupported hardware context type is rejected cleanly before loading
    mods = make_mods("lrhwtype_mods", chaos=False, challenges=False)
    write_file(mods / "lrprobe.lua", LRHWTYPE)
    extra = {"MAD2_MENU": "0", "MAD2_SND_OFF": "1", "MOCK_LR_HW": "1", "MOCK_LR_HW_REQUIRED": "1",
             "MOCK_LR_HW_TYPE": "2"}
    r, log = run_game("lrhwtype", 3, mods, extra=extra)
    need(log, "mock-lr: hw_render requested type=2 accepted=0",
         "lrprobe: hwtype load ok=false err=core requested unsupported hardware context type 2")
    say("ok 5: unsupported hardware context rejected")

OWNERPROBE = r'''local mod = { id = "aaopen", name = "AA Open", version = "1.0" }
local funcs = modloader and modloader.log
local function log(s) modloader.log("aaopen: " .. tostring(s)) end
local kept = nil
function mod.init()
  local id, err = libretro.open { core = "nescore/fceumm_libretro.so", system_dir = "nescore", save_dir = "nescore" }
  log("open id=" .. tostring(id) .. " err=" .. tostring(err))
  kept = id
  if kept then
    local ok, lerr = libretro.load_game(kept, "nescore/smb1.nes")
    log("load ok=" .. tostring(ok) .. " err=" .. tostring(lerr))
  end
end
function mod.on_unload() log("unload kept=" .. tostring(kept)); kept = nil end
return mod
'''

def test_owner_cleanup():
    mods = make_mods("owner_mods", chaos=False, challenges=False)
    # no other mods in this folder: the first row of the Mods page is aaopen
    write_file(mods / "aaopen.lua", OWNERPROBE)
    actions = [
        (2.0, "click", 250, 152),
        (3.2, "click", 460, 269),
    ]
    r, log = run_game("owner", 5, mods, extra={"MAD2_SND_OFF": "1"}, menu_actions=actions)
    need(log, "aaopen: open id=", "aaopen: load ok=true err=nil",
         "mock-lr: load_game path=", "aaopen disabled (live unloaded)",
         "aaopen: unload kept=")
    un = log.index("aaopen: unload kept=")
    if "mock-lr: deinit" not in log[un:]:
        raise AssertionError("kept libretro engine was not closed after live disable")
    say("ok 1b: owner cleanup and on_unload order on live disable")

# ---- challenge integration runs -------------------------------------------------------------
def test_nes_features():
    cfg = {
        "random_level_start": True, "debug_force_world": 3, "debug_force_level": 2,
        "mute_music": True, "auto_stop_on_level_complete": True,
        "nes_broadcast": True, "nes_user_index": 0, "n64_renderer": "software",
    }
    init_code = f'''  log("init")
{init_ach_all()}
  local ny = achievements.get("new_york_or_bust")
  log("native name=" .. tostring(ny.name) .. " points=" .. tostring(ny.points) .. " unlocked=" .. tostring(ny.unlocked))
  local lc = 0; for _ in pairs(achievements.list()) do lc = lc + 1 end
  log("listcount=" .. lc)
  local ok, err = pcall(achievements.define, {{ id = "challenges.nes", name = "Steal", text = "x", points = 1 }})
  log("dup_define ok=" .. tostring(ok) .. " err=" .. tostring(err))
  local ok2, e2 = pcall(achievements.unlock, "challenges.nes")
  log("steal_unlock ok=" .. tostring(ok2) .. " err=" .. tostring(e2))
  local ok3, e3 = pcall(achievements.unlock, "new_york_or_bust")
  log("game_unlock ok=" .. tostring(ok3) .. " err=" .. tostring(e3))'''
    frame_code = f'''  if frame == 20 then
    log("before_nes")
    emit("NesChallenge"); ach("challenges.nes")
  end
  if frame == 75 then
    log("after_auto_stop")
    ach("challenges.nes")
    emit("NesChallenge"); ach("challenges.nes")
  end
  if frame == 90 then ach("challenges.nes") end'''
    mods = make_mods("nes_basic_mods", cfg=cfg, probe=make_probe(init_code, frame_code))
    extra = {"MAD2_MENU": "0", "MAD2_SND_OFF": "1", "MOCK_LR_LOG_RAM": "1", "MOCK_LR_MUSIC_SIM": "1",
             "MOCK_LR_NES_SIM": "1"}
    r, log = run_game("nes_basic", 5, mods, extra=extra)
    need(log,
         "zzprobe: init",
         f"zzprobe: listcount={NATIVE_COUNT + 8}",
         "zzprobe: native name=New York or Bust points=25 unlocked=nil",
         "zzprobe: dup_define ok=false err=achievements.define: \"challenges.nes\": id must begin with the mod id followed by a dot",
         "zzprobe: steal_unlock ok=false err=achievements: \"challenges.nes\" belongs to another mod",
         "zzprobe: game_unlock ok=false err=achievements: \"new_york_or_bust\" is the game's own",
         "zzprobe: emit NesChallenge result=1",
         "Chaos: Super Mario Bros. Challenge",
         "mad2-ach: unlocked \"Emulator: Super Mario Bros.\" (a mod)",
         "Chaos Mode: RandomLevelStart (NesChallenge): picked World 3-2 [DebugForceWorld]",
         "mock-lr: nes_ram world=2 level=1 area=1 hard=0",
         "mock-lr: music evq=128 areaq=16 evbuf=0 areabuf=16",
         "Chaos Mode: Level complete detected (world=1 level=2) -- stopping NesChallenge",
         "Chaos Mode: NesChallenge cleared (paused -- core/ROM stay loaded)",
         "zzprobe: after_auto_stop")
    need_count(log, "Chaos Mode: NesChallenge applied", 2)
    need_count(log, "Chaos Mode: Core loaded: nescore/fceumm_libretro.so", 1)
    need_count(log, "Chaos Mode: ROM loaded (NesChallenge): nescore/smb1.nes", 1)
    need_count(log, "mad2-ach: unlocked \"Emulator: Super Mario Bros.\" (a mod)", 1)
    # first frame all 8 still locked (loading definitions does not unlock)
    for e, a, _, _ in CHALLENGES:
        need(log, f"zzprobe: ach {a} unlocked=nil name=")
    i_before = log.index("zzprobe: before_nes")
    i_clear = log.index("Chaos Mode: NesChallenge cleared")
    i_after = log.index("zzprobe: after_auto_stop")
    if not (i_before < i_clear < i_after):
        raise AssertionError("auto-stop clear was not between before_nes and after_auto_stop")
    st = save_text(r)
    need_ach_line(st, "challenges.nes")
    for a in ACH_IDS[1:]:
        forbid_ach_line(st, a)
    say("ok 6: NES restart random level/music mute/auto-stop/achievement")

def test_nes_pixels():
    cfg = {"random_level_start": False, "auto_stop_on_level_complete": False, "mute_music": False,
           "nes_broadcast": True, "nes_user_index": 0, "n64_renderer": "software"}
    frame_code = '''  if frame == 5 then emit("NesChallenge"); ach("challenges.nes") end'''
    mods = make_mods("nes_pixels_mods", cfg=cfg, probe=make_probe("", frame_code))
    extra = {"MAD2_MENU": "0", "MAD2_SND_OFF": "1", "MOCK_LR_STRIPES": "1", "MOCK_LR_COLOR_TOP": "FF0000",
             "MOCK_LR_COLOR_BOTTOM": "0000FF", "AT": "60"}
    r, log = run_game("nes_pixels", 4, mods, extra=extra)
    need(log, "Chaos Mode: NesChallenge applied",
         "mad2-ach: unlocked \"Emulator: Super Mario Bros.\" (a mod)")
    shots = sorted((r / "shots").glob("bb-dump-*.ppm"))
    dumps = {int(p.stem.split("-")[-1]): PPM(p) for p in shots}
    if 60 not in dumps:
        raise AssertionError(f"missing shot 60, have {sorted(dumps)}")
    im = dumps[60]
    for x, y in [(20, 20), (im.w - 20, 20), (im.w // 2, im.h // 4)]:
        if not im.near(x, y, (255, 0, 0), 1):
            raise AssertionError(f"NES full-frame top at ({x},{y}) = {im.pixel(x, y)}")
    for x, y in [(20, im.h - 20), (im.w - 20, im.h - 20), (im.w // 2, im.h * 3 // 4)]:
        if not im.near(x, y, (0, 0, 255), 1):
            raise AssertionError(f"NES full-frame bottom at ({x},{y}) = {im.pixel(x, y)}")
    # No black pillarbox bars: the emulator picture replaces the whole game picture.
    for x, y in [(2, im.h // 2), (im.w - 3, im.h // 2), (im.w // 2, 2), (im.w // 2, im.h - 3)]:
        if im.pixel(x, y) == (0, 0, 0):
            raise AssertionError(f"NES picture has a black bar at ({x},{y})")
    say("ok 6b: NES full-frame video replaces the game picture")

def test_nes_clear_refresh():
    cfg = {"random_level_start": False, "auto_stop_on_level_complete": False, "mute_music": False,
           "nes_broadcast": True, "nes_user_index": 0, "n64_renderer": "software"}
    frame_code = '''  if frame == 5 then emit("NesChallenge"); ach("challenges.nes") end
  if step("reemit.txt") then log("reemit"); emit("NesChallenge") end'''
    mods = make_mods("nes_controls_mods", cfg=cfg, probe=make_probe("", frame_code))
    extra = {"MAD2_MENU": "0", "MAD2_SND_OFF": "1", "KEYS": "3500+150=64;5000+150=21"}
    writers = [(4500, "write", str(mods / "data" / "reemit.txt"), "1")]
    r, log = run_game("nes_controls", 7, mods, extra=extra, writer_actions=writers)
    need(log,
         "Chaos Mode: NesChallenge applied",
         "Chaos Mode: TestClearKey pressed -- clearing NesChallenge",
         "Chaos Mode: NesChallenge cleared (paused -- core/ROM stay loaded)",
         "zzprobe: marker reemit.txt", "zzprobe: reemit",
         "Chaos Mode: RefreshGameKey pressed -- forcing fresh reload of NesChallenge")
    need_count(log, "Chaos Mode: NesChallenge applied", 3)
    need_count(log, "Chaos Mode: Core loaded: nescore/fceumm_libretro.so", 1)
    need_count(log, "Chaos Mode: ROM loaded (NesChallenge): nescore/smb1.nes", 2)
    i1 = log.index("Chaos Mode: NesChallenge applied")
    ic = log.index("Chaos Mode: TestClearKey pressed -- clearing NesChallenge")
    im = log.index("zzprobe: reemit")
    ir = log.index("Chaos Mode: RefreshGameKey pressed -- forcing fresh reload of NesChallenge")
    if not (i1 < ic < im < ir):
        raise AssertionError("NES clear/reemit/refresh order wrong")
    say("ok 6c: Clear pauses (no core/ROM reload), re-trigger resumes, R key refreshes ROM")

def test_nes_input():
    cfg = {"random_level_start": False, "nes_broadcast": True, "nes_user_index": 0, "n64_renderer": "software"}
    frame_code = '''  if frame == 2 then emit("NesChallenge"); ach("challenges.nes") end
  if frame % 10 == 0 then padlog("f" .. frame) end'''
    mods = make_mods("nes_input_mods", cfg=cfg, probe=make_probe("", frame_code))
    pads = "2500+2500=0x55035;5200+1800=0x9200a"
    extra = {"MAD2_MENU": "0", "MAD2_SND_OFF": "1", "PADS": pads,
             "MOCK_LR_LOG_RAM": "1", "MOCK_LR_MUSIC_SIM": "0"}
    r, log = run_game("nes_input", 8, mods, extra=extra)
    need(log, "Chaos Mode: NesChallenge applied",
         "mad2-ach: unlocked \"Emulator: Super Mario Bros.\" (a mod)",
         "mock-lr: nes_mask=0x015d A=1 B=1 SELECT=1 START=1 UP=1 DOWN=0 LEFT=1 RIGHT=0",
         "mock-lr: nes_mask=0x00e1 A=0 B=1 SELECT=0 START=0 UP=0 DOWN=1 LEFT=1 RIGHT=1")
    pads_log = [ln for ln in log.splitlines() if "zzprobe: pad " in ln]
    if not pads_log:
        raise AssertionError("no pad logs from probe")
    if not any("raw_btn=0x5035" in ln and "raw_lx=-32767" in ln and "raw_ly=32767" in ln
               and "over_btn=0x0000" in ln and "over_lx=0 over_ly=0" in ln for ln in pads_log):
        raise AssertionError("did not see raw event1 while input blocked:\n" + "\n".join(pads_log[:15]))
    if not any("raw_btn=0x200a" in ln and "raw_lx=-32767" in ln and "raw_ly=-32767" in ln
               and "over_btn=0x0000" in ln and "over_lx=0 over_ly=0" in ln for ln in pads_log):
        raise AssertionError("did not see raw event2 while input blocked:\n" + "\n".join(pads_log[:15]))
    say("ok 7: raw controller input to emulator while game input is blocked")

def test_fds_switch():
    cfg = {"random_level_start": False, "n64_renderer": "software"}
    frame_code = f'''  if frame == 10 then emit("NesLostLevelsChallenge"); ach("challenges.nes_lost_levels") end
  if frame == 70 then
    log("before_switch")
    emit("NesChallenge"); ach("challenges.nes")
  end
  if frame == 85 then
    ach("challenges.nes_lost_levels"); ach("challenges.nes")
  end'''
    mods = make_mods("fds_mods", cfg=cfg, probe=make_probe("", frame_code))
    extra = {"MAD2_MENU": "0", "MAD2_SND_OFF": "1", "MOCK_LR_FDS_SIM": "1", "MOCK_LR_LOG_RAM": "1"}
    r, log = run_game("fds", 5, mods, extra=extra)
    need(log,
         "Chaos Mode: ROM loaded (NesLostLevelsChallenge): nescore/smb2j.fds",
         "Chaos Mode: FDS disk-swap: auto-answering DiskIOTask=2",
         "Chaos Mode: FDS disk-swap: auto-answering DiskIOTask=3",
         "mock-lr: fds_r_pulse_seen=1",
         "Chaos Mode: Unloading NesLostLevelsChallenge to switch to NesChallenge",
         "Chaos Mode: ROM loaded (NesChallenge): nescore/smb1.nes",
         "mad2-ach: unlocked \"Emulator: Lost Levels\" (a mod)",
         "mad2-ach: unlocked \"Emulator: Super Mario Bros.\" (a mod)",
         "Chaos Mode: NesLostLevelsChallenge cleared (paused -- core/ROM stay loaded)",
         "zzprobe: before_switch")
    need_count(log, "mock-lr: fds_r_pulse_seen=1", 2)
    need_count(log, "Chaos Mode: Core loaded: nescore/fceumm_libretro.so", 1)
    st = save_text(r)
    need_ach_line(st, "challenges.nes_lost_levels")
    need_ach_line(st, "challenges.nes")
    say("ok 8: FDS disk swap pulses and switching NES games in one engine")

def test_n64_sw():
    cfg = {"random_level_start": False, "n64_renderer": "software", "n64_broadcast": True, "n64_user_index": 0}
    frame_code = '''  if frame == 2 then emit("N64Sm64Challenge"); ach("challenges.n64_sm64") end
  if frame % 10 == 0 then padlog("f" .. frame) end'''
    mods = make_mods("n64sw_mods", cfg=cfg, probe=make_probe("", frame_code))
    pads = "2500+3000=0x2445319"
    extra = {"MAD2_MENU": "0", "MAD2_SND_OFF": "1", "PADS": pads,
             "MOCK_LR_LOG_VARS": "1", "MOCK_LR_STRIPES": "1", "MOCK_LR_COLOR_TOP": "00FF00",
             "MOCK_LR_COLOR_BOTTOM": "0000FF", "AT": "60"}
    r, log = run_game("n64sw", 5, mods, extra=extra)
    need(log,
         "Chaos Mode: ROM loaded (N64Sm64Challenge): n64core/sm64.z64",
         "mad2-ach: unlocked \"Emulator: Super Mario 64\" (a mod)",
         "mock-lr: n64_btn=0x1c9b lx=0 ly=-32767 rx=32767 ry=0")
    for k, v in [("mupen64plus-rdp-plugin", "angrylion"), ("mupen64plus-cpucore", "dynamic_recompiler"),
                 ("mupen64plus-rsp-plugin", "cxd4"), ("mupen64plus-astick-deadzone", "15"),
                 ("mupen64plus-astick-sensitivity", "100"), ("mupen64plus-EnableTextureCache", "-"),
                 ("mupen64plus-EnableLODEmulation", "-"), ("mupen64plus-EnableShadersStorage", "-"),
                 ("mupen64plus-txFilterIgnoreBG", "-"), ("mupen64plus-MaxTxCacheSize", "-")]:
        need(log, f"mock-lr: var {k}={v}")
    pads_log = [ln for ln in log.splitlines() if "zzprobe: pad " in ln]
    if not any("raw_btn=0x5319" in ln and "raw_lx=0" in ln and "raw_ly=32767" in ln
               and "over_btn=0x0000" in ln and "over_lx=0 over_ly=0" in ln for ln in pads_log):
        raise AssertionError("N64 pad raw state while blocked not seen:\n" + "\n".join(pads_log[:15]))
    shots = sorted((r / "shots").glob("bb-dump-*.ppm"))
    if len(shots) != 1:
        raise AssertionError(f"expected one shot, got {shots}")
    im = PPM(shots[0])
    if not (im.near(20, 20, (0, 255, 0), 1) and im.near(im.w - 20, 20, (0, 255, 0), 1)
            and im.near(20, im.h - 20, (0, 0, 255), 1) and im.near(im.w - 20, im.h - 20, (0, 0, 255), 1)):
        raise AssertionError(f"N64 software frame pixels wrong: top={im.pixel(20, 20)} bottom={im.pixel(20, im.h - 20)}")
    say("ok 9: N64 software renderer, options, raw input/block and full-frame video")

def test_n64_hw():
    cfg = {"random_level_start": False, "n64_renderer": "hardware", "n64_broadcast": True, "n64_user_index": 0}
    frame_code = '''  if frame == 30 then emit("N64Sm64Challenge"); ach("challenges.n64_sm64") end'''
    mods = make_mods("n64hw_mods", cfg=cfg, probe=make_probe("", frame_code))
    extra = {"MAD2_MENU": "0", "MAD2_SND_OFF": "1", "MOCK_LR_LOG_VARS": "1", "MOCK_LR_HW": "1",
             "MOCK_LR_HW_REQUIRED": "1", "MOCK_LR_HW_TYPE": "1", "MOCK_LR_STRIPES": "1",
             "MOCK_LR_COLOR_TOP": "FF0000", "MOCK_LR_COLOR_BOTTOM": "0000FF", "AT": "120"}
    r, log = run_game("n64hw", 5, mods, extra=extra)
    need(log,
         "mock-lr: hw_render requested type=1 accepted=1",
         "mock-lr: hw context_reset",
         "Chaos Mode: ROM loaded (N64Sm64Challenge): n64core/sm64.z64",
         "Chaos Mode: N64Sm64Challenge applied",
         "mad2-ach: unlocked \"Emulator: Super Mario 64\" (a mod)")
    for k, v in [("mupen64plus-rdp-plugin", "gliden64"), ("mupen64plus-cpucore", "dynamic_recompiler"),
                 ("mupen64plus-rsp-plugin", "hle"), ("mupen64plus-astick-deadzone", "15"),
                 ("mupen64plus-astick-sensitivity", "100"), ("mupen64plus-EnableTextureCache", "True"),
                 ("mupen64plus-EnableLODEmulation", "True"), ("mupen64plus-EnableShadersStorage", "True"),
                 ("mupen64plus-txFilterIgnoreBG", "True"), ("mupen64plus-MaxTxCacheSize", "8000")]:
        need(log, f"mock-lr: var {k}={v}")
    shots = sorted((r / "shots").glob("bb-dump-*.ppm"))
    if len(shots) != 1:
        raise AssertionError(f"expected one shot, got {shots}")
    im = PPM(shots[0])
    if not (im.near(20, 20, (255, 0, 0), 1) and im.near(im.w - 20, 20, (255, 0, 0), 1)
            and im.near(20, im.h - 20, (0, 0, 255), 1) and im.near(im.w - 20, im.h - 20, (0, 0, 255), 1)):
        raise AssertionError(f"N64 hardware frame pixels wrong: top={im.pixel(20, 20)} bottom={im.pixel(20, im.h - 20)}")
    say("ok 10: N64 hardware renderer (OpenGL FBO) options and full-frame video")

def test_missing_files():
    # missing core
    cfg = {"nes_core": "nescore/nope.so", "random_level_start": False}
    frame_code = '''  if frame == 10 then
    ach("challenges.nes")
    emit("NesChallenge"); ach("challenges.nes")
  end'''
    mods = make_mods("missing_core_mods", cfg=cfg, probe=make_probe("", frame_code))
    extra = {"MAD2_MENU": "0", "MAD2_SND_OFF": "1"}
    r, log = run_game("missing_core", 3, mods, extra=extra)
    need(log, "Chaos Mode: NesChallenge: core/ROM not ready -- core file not found: nescore/nope.so; effect not applied",
         "zzprobe: ach challenges.nes unlocked=nil")
    forbid(log, "Chaos Mode: NesChallenge applied", "mad2-ach: unlocked \"Emulator: Super Mario Bros.\"")
    if "mock-lr: init" in log:
        raise AssertionError("missing core should never be loaded")
    forbid_ach_line(save_text(r), "challenges.nes")

    # missing ROM
    cfg = {"nes_rom": "nescore/nope.nes", "random_level_start": False}
    mods = make_mods("missing_rom_mods", cfg=cfg, probe=make_probe("", frame_code))
    r, log = run_game("missing_rom", 3, mods, extra=extra)
    need(log, "Chaos Mode: Core loaded: nescore/fceumm_libretro.so",
         "Chaos Mode: NesChallenge: ROM not ready -- game file not found: nescore/nope.nes; effect not applied")
    forbid(log, "Chaos Mode: NesChallenge applied", "mad2-ach: unlocked \"Emulator: Super Mario Bros.\"")
    forbid_ach_line(save_text(r), "challenges.nes")

    # missing FDS BIOS: FDS fails cleanly, cartridge still works in the same run
    cfg = {"random_level_start": False}
    frame_code = '''  if frame == 10 then
    emit("NesLostLevelsChallenge"); ach("challenges.nes_lost_levels")
  end
  if frame == 30 then
    emit("NesChallenge"); ach("challenges.nes")
  end'''
    mods = make_mods("missing_bios_mods", cfg=cfg, bios=False, probe=make_probe("", frame_code))
    extra = {"MAD2_MENU": "0", "MAD2_SND_OFF": "1", "MOCK_LR_REQUIRE_BIOS": "1"}
    r, log = run_game("missing_bios", 4, mods, extra=extra)
    need(log, "mock-lr: load_game refused: missing", "/nescore/disksys.rom",
         "Chaos Mode: NesLostLevelsChallenge: ROM not ready -- core refused the game file (missing BIOS/firmware or unsupported format?) (FDS games also need disksys.rom in the NES system directory nescore); effect not applied",
         "Chaos Mode: NesChallenge applied",
         "mad2-ach: unlocked \"Emulator: Super Mario Bros.\" (a mod)")
    forbid(log, "mad2-ach: unlocked \"Emulator: Lost Levels\" (a mod)")
    st = save_text(r)
    forbid_ach_line(st, "challenges.nes_lost_levels")
    need_ach_line(st, "challenges.nes")
    say("ok 11: missing core/ROM/FDS BIOS fail cleanly without applying or unlocking")

def test_all8():
    cfg = {"random_level_start": False, "n64_renderer": "software", "nes_broadcast": True,
           "n64_broadcast": True, "standalone_broadcast": True, "mute_music": False}
    schedule = [(20, "NesChallenge"), (55, "N64Sm64Challenge"), (90, "NesChallenge"),
                (125, "NesLostLevelsChallenge"), (160, "PongChallenge"), (195, "SnakeChallenge"),
                (230, "TetraminosChallenge"), (265, "ChessChallenge"), (300, "MinesweeperChallenge"),
                (335, "N64Sm64Challenge")]
    def block(effect):
        return f'''  if frame == {next(n for n, e in schedule if e == effect and (not hasattr(block, 'seen') or effect not in block.seen))} then
    emit("{effect}"); ach("{BY_EFFECT[effect][1]}")
  end'''
    # build explicit frame code because NES/N64 are triggered twice
    lines = []
    for fr, eff in schedule:
        lines.append(f'  if frame == {fr} then emit("{eff}"); ach("{BY_EFFECT[eff][1]}") end')
    lines.append('  if frame == 370 then log("all8_done") end')
    init_code = f'''  log("init")
{init_ach_all()}
  local ny = achievements.get("new_york_or_bust")
  log("native name=" .. tostring(ny.name) .. " points=" .. tostring(ny.points))
  local lc = 0; for _ in pairs(achievements.list()) do lc = lc + 1 end
  log("listcount=" .. lc)'''
    mods = make_mods("all8_mods", cfg=cfg, probe=make_probe(init_code, "\n".join(lines)))
    extra = {"MAD2_MENU": "0", "MAD2_SND_OFF": "1"}
    r, log = run_game("all8", 8, mods, extra=extra)
    need(log, "zzprobe: all8_done", f"zzprobe: listcount={NATIVE_COUNT + 8}")
    for e, a, disp, aname in CHALLENGES:
        need(log, f"mad2-ach: unlocked \"{aname}\" (a mod)")
    need_count(log, "mad2-ach: unlocked \"Emulator: Super Mario Bros.\" (a mod)", 1)
    need_count(log, "mad2-ach: unlocked \"Emulator: Super Mario 64\" (a mod)", 1)
    need_count(log, "Chaos Mode: Core loaded: nescore/fceumm_libretro.so", 1)
    need_count(log, "Chaos Mode: Core loaded: n64core/mupen64plus_next_libretro.so", 1)
    need_count(log, "Chaos Mode: ROM loaded (NesChallenge): nescore/smb1.nes", 1)
    need_count(log, "Chaos Mode: ROM loaded (N64Sm64Challenge): n64core/sm64.z64", 1)
    need(log, "Chaos Mode: Unloading NesChallenge to switch to NesLostLevelsChallenge")
    st = save_text(r)
    lines_saved = challenge_lines(st)
    if sorted(lines_saved) != sorted(ACH_IDS):
        raise AssertionError(f"expected 8 challenge lines, got {sorted(lines_saved)}:\n{st}")
    for a in ACH_IDS:
        need_ach_line(st, a)
    say("ok 12: all eight challenges unlock their own achievement, two independent engines, resume without reload")

    # Restart with the same saves: all unlocked persisted, re-activation idempotent and no new unlocks.
    rest_lines = []
    for fr, eff in [(20, "PongChallenge"), (60, "N64Sm64Challenge"), (100, "NesChallenge")]:
        rest_lines.append(f'  if frame == {fr} then emit("{eff}"); ach("{BY_EFFECT[eff][1]}") end')
    rest_lines.append('  if frame == 130 then log("restart_done") end')
    mods = make_mods("all8_restart_mods", cfg=cfg,
                     probe=make_probe(f'  log("init")\n{init_ach_all()}', "\n".join(rest_lines)))
    r2, log2 = run_game("all8_restart", 5, mods, extra={"MAD2_MENU": "0", "MAD2_SND_OFF": "1"}, saves=r / "saves")
    need(log2, "zzprobe: restart_done")
    for a in ACH_IDS:
        if f"zzprobe: ach {a} unlocked=" not in log2:
            raise AssertionError(f"restart did not show persisted {a}")
    forbid(log2, "mad2-ach: unlocked ")
    st2 = save_text(r2)
    if challenge_lines(st2) != lines_saved:
        raise AssertionError(f"challenge save lines changed across restart:\n{st}\n---\n{st2}")
    say("ok 13: persistence across restart and idempotent re-activation")

def test_standalone():
    cfg = {"standalone_broadcast": True, "standalone_user_index": 0, "n64_renderer": "software",
           "chess_ai": False}
    schedule = [(15, "PongChallenge", 35), (55, "SnakeChallenge", 75), (95, "TetraminosChallenge", 115),
                (135, "ChessChallenge", 155), (175, "MinesweeperChallenge", 195)]
    lines = []
    for fr, eff, _ in schedule:
        lines.append(f'  if frame == {fr} then emit("{eff}"); ach("{BY_EFFECT[eff][1]}") end')
    lines.append('  if frame == 210 then log("standalone_done") end')
    mods = make_mods("standalone_mods", cfg=cfg, probe=make_probe("", "\n".join(lines)))
    extra = {"MAD2_MENU": "0", "MAD2_SND_OFF": "1", "AT": ",".join(str(d) for _, _, d in schedule)}
    r, log = run_game("standalone", 6, mods, extra=extra)
    need(log, "zzprobe: standalone_done")
    expect_bgs = {
        "PongChallenge": ((10, 18, 28), (140, 180)),
        "SnakeChallenge": ((8, 18, 10), None),
        "TetraminosChallenge": ((12, 16, 26), (540, 200)),
        "ChessChallenge": ((18, 24, 32), (540, 200)),
        "MinesweeperChallenge": ((16, 20, 24), (100, 200)),
    }
    shots = {int(p.stem.split("-")[-1]): PPM(p) for p in (r / "shots").glob("bb-dump-*.ppm")}
    for i, (fr, eff, at) in enumerate(schedule):
        if i > 0:
            prev = schedule[i - 1][1]
            need(log, f"Chaos Mode: {prev} cleared")
        need(log, f"Chaos Mode: {eff} applied")
        if at not in shots:
            raise AssertionError(f"missing standalone shot {at}; have {sorted(shots)}")
        im = shots[at]
        if im.w != 640 or im.h != 360:
            raise AssertionError(f"unexpected dump size {im.w}x{im.h}")
        for x, y in [(20, 180), (630, 180), (20, 20), (630, 340)]:
            if not im.near(x, y, (0, 0, 0), 1):
                raise AssertionError(f"{eff}: pillarbox at ({x},{y}) = {im.pixel(x, y)}")
        bg, pt = expect_bgs[eff]
        if pt is not None:
            sx, sy = pt
            if not im.near(sx, sy, bg, 2):
                raise AssertionError(f"{eff}: expected canvas bg {bg} at ({sx},{sy}), got {im.pixel(sx, sy)}")
        # opaque takeover: the whole canvas area sample is not the title screen; validate many pixels are bg-ish
        inside = sum(1 for x in range(100, 540, 40) for y in range(20, 340, 40) if im.near(x, y, bg, 4))
        if inside < 10:
            raise AssertionError(f"{eff}: canvas does not look opaque (only {inside} bg samples)")
    st = save_text(r)
    for _, eff, _, _ in [(x[0], x[0], 0, 0) for x in []]:
        pass
    for _, eff, _ in schedule:
        need_ach_line(st, BY_EFFECT[eff][1])
        need(log, f"mad2-ach: unlocked \"{BY_EFFECT[eff][3]}\" (a mod)")
    say("ok 14: standalone games draw opaque 4:3 full-frame canvases and switch cleanly")

    # Universal quit combo (BACK+START held 0.5 s) for a standalone challenge; block released.
    cfg2 = {"standalone_broadcast": True, "standalone_user_index": 0, "n64_renderer": "software",
            "pong_test_trigger_vk": 0}
    frame_code = '''  if frame == 2 then emit("PongChallenge"); ach("challenges.pong") end
  if frame % 8 == 0 then padlog("f" .. frame) end'''
    mods = make_mods("quit_mods", cfg=cfg2, probe=make_probe("", frame_code))
    extra = {"MAD2_MENU": "0", "MAD2_SND_OFF": "1",
             "PADS": "2500+4500=0x30", "AT": "90,1000"}
    r, log = run_game("standalone_quit", 8, mods, extra=extra)
    need(log, "Chaos Mode: PongChallenge applied",
         "mad2-ach: unlocked \"Pong Challenge\" (a mod)",
         "Chaos Mode: Universal quit combo held -- clearing PongChallenge",
         "Chaos Mode: PongChallenge cleared")
    pads_log = [ln for ln in log.splitlines() if "zzprobe: pad " in ln]
    if not any("raw_btn=0x0030" in ln and "over_btn=0x0000" in ln for ln in pads_log):
        raise AssertionError("combo never reached raw pad while blocked")
    if not any("raw_btn=0x0030" in ln and "over_btn=0x0030" in ln for ln in pads_log):
        raise AssertionError("input block was not released after universal quit combo")
    shots = {int(p.stem.split("-")[-1]): PPM(p) for p in (r / "shots").glob("bb-dump-*.ppm")}
    if 90 in shots:
        im = shots[90]
        if not (im.near(20, 180, (0, 0, 0), 1) and im.near(140, 180, (10, 18, 28), 2)):
            raise AssertionError(f"Pong canvas not visible before quit: {(im.pixel(20, 180), im.pixel(140, 180))}")
    if 1000 in shots:
        im = shots[1000]
        if im.near(140, 180, (10, 18, 28), 2) and im.near(20, 180, (0, 0, 0), 1):
            raise AssertionError("Pong canvas still drawn after universal quit combo")
    say("ok 15: standalone universal quit combo clears effect and releases input block")

def test_live_reload():
    # Fresh saves: disable challenges mod, activate Snake (must not unlock), unlock own achievement,
    # enable, activate Pong (unlocks), reload, failed reload keeps previous.
    data = None
    probe_init = '''  log("init")
  achievements.define{ id = "zzprobe.extra", name = "Extra", text = "Extra test", points = 1 }
  local lc = 0; for _ in pairs(achievements.list()) do lc = lc + 1 end
  log("listcount=" .. lc)'''
    frame_code = '''  if step("unlock_extra.txt") then
    local ok, r = pcall(achievements.unlock, "zzprobe.extra")
    log("own_unlock ok=" .. tostring(ok) .. " r=" .. tostring(r))
  end
  if step("step_a.txt") then
    log("step_a")
    local ok, a = pcall(achievements.get, "challenges.snake")
    log("step_a snake_get_ok=" .. tostring(ok) .. " val=" .. tostring(a))
    emit("SnakeChallenge")
    local ok2, a2 = pcall(achievements.get, "challenges.snake")
    log("step_a2 snake_get_ok=" .. tostring(ok2) .. " val=" .. tostring(a2))
    local ok3, a3 = pcall(achievements.get, "zzprobe.extra")
    log("step_a extra=" .. tostring(ok3 and a3.unlocked or a3))
  end
  if step("step_b.txt") then
    log("step_b")
    local ok, a = pcall(achievements.get, "challenges.snake")
    log("step_b snake ok=" .. tostring(ok) .. " unlocked=" .. tostring(ok and tostring(a.unlocked) or a))
    emit("PongChallenge"); ach("challenges.pong")
  end
  if step("step_c.txt") then
    log("step_c")
    ach("challenges.pong")
    local lc = 0; for _ in pairs(achievements.list()) do lc = lc + 1 end
    log("listcount2=" .. lc)
  end
  if step("step_d.txt") then
    log("step_d")
    ach("challenges.pong")
    local ok, a = pcall(achievements.get, "challenges.snake")
    log("step_d snake ok=" .. tostring(ok) .. " unlocked=" .. tostring(ok and tostring(a.unlocked) or a))
  end'''
    cfg = {"random_level_start": False, "n64_renderer": "software"}
    mods = make_mods("live_mods", cfg=cfg, probe=make_probe(probe_init, frame_code))
    data = mods / "data"
    actions = [
        (2.0, "click", 250, 152),                    # Mods category
        (2.8, "click", 460, 269),                    # disable challenges (row 1)
        (3.3, "write", str(data / "unlock_extra.txt"), "1"),
        (3.9, "write", str(data / "step_a.txt"), "1"),
        (4.7, "click", 460, 269),                    # enable challenges
        (5.3, "write", str(data / "step_b.txt"), "1"),
        (6.2, "click", 967, 269),                    # Reload challenges (enabled)
        (6.8, "write", str(data / "step_c.txt"), "1"),
        (7.4, "write", str(mods / "challenges.lua"), "local = broken\n"),
        (8.2, "click", 967, 269),                    # broken reload must keep previous
        (8.9, "write", str(data / "step_d.txt"), "1"),
    ]
    r, log = run_game("live", 12, mods, menu_actions=actions)
    need(log,
         "challenges disabled (live unloaded)",
         "challenges enabled (live reloaded)",
         "challenges reloaded (enabled) [Challenge Achievements]",
         "challenges reload failed (kept previous)",
         "zzprobe: marker step_a.txt", "zzprobe: step_a",
         "zzprobe: own_unlock ok=true r=true",
         "mad2-ach: unlocked \"Extra\" (a mod)",
         "Chaos: Snake Challenge",
         "zzprobe: step_a2 snake_get_ok=false",
         "zzprobe: marker step_b.txt", "zzprobe: step_b",
         "zzprobe: step_b snake ok=true unlocked=nil",
         "Chaos: Pong Challenge",
         "mad2-ach: unlocked \"Pong Challenge\" (a mod)",
         "zzprobe: marker step_c.txt", "zzprobe: step_c",
         "zzprobe: marker step_d.txt", "zzprobe: step_d")
    need(log, f"zzprobe: listcount={NATIVE_COUNT + 9}")
    need(log, f"zzprobe: listcount2={NATIVE_COUNT + 9}")
    forbid(log, "mad2-ach: unlocked \"Snake Challenge\" (a mod)")
    need_count(log, "mad2-ach: unlocked \"Pong Challenge\" (a mod)", 1)
    st = save_text(r)
    forbid_ach_line(st, "challenges.snake")
    need_ach_line(st, "challenges.pong")
    need_ach_line(st, "zzprobe.extra")
    if len(challenge_lines(st)) != 1:
        raise AssertionError(f"expected only pong challenge line:\n{st}")
    say("ok 16: live disable/enable/reload/failed reload and activation rules")

def test_live_absent():
    # Use all8 saves: disable challenges mod, unlock another mod's achievement; lines stay intact.
    base = WORK / "all8_restart"
    if not (base / "saves" / "achievements.txt").exists():
        raise AssertionError("all8_restart saves missing")
    before_st = (base / "saves" / "achievements.txt").read_text()
    before_lines = challenge_lines(before_st)
    probe_init = '''  log("init")
  achievements.define{ id = "zzprobe.other", name = "Other", text = "Other test", points = 1 }
  local ok, a = pcall(achievements.get, "challenges.pong")
  log("initial_get ok=" .. tostring(ok) .. " unlocked=" .. tostring(ok and tostring(a.unlocked) or a))'''
    frame_code = '''  if step("unlock_other.txt") then
    log("unlock_other")
    local ok, r = pcall(achievements.unlock, "zzprobe.other")
    log("unlock_other ok=" .. tostring(ok) .. " r=" .. tostring(r))
    local g, a = pcall(achievements.get, "challenges.pong")
    log("after_disable_get ok=" .. tostring(g) .. " val=" .. tostring(a))
  end'''
    mods = make_mods("absent_mods", cfg={"random_level_start": False}, probe=make_probe(probe_init, frame_code))
    actions = [
        (2.0, "click", 250, 152),
        (2.8, "click", 460, 269),                    # disable challenges
        (3.4, "write", str(mods / "data" / "unlock_other.txt"), "1"),
    ]
    r, log = run_game("live_absent", 5, mods, extra={"MAD2_SND_OFF": "1"}, saves=base / "saves", menu_actions=actions)
    need(log,
         "zzprobe: initial_get ok=true",
         "challenges disabled (live unloaded)",
         "zzprobe: unlock_other ok=true r=true",
         "mad2-ach: unlocked \"Other\" (a mod)",
         "zzprobe: after_disable_get ok=false")
    st = save_text(r)
    after_lines = challenge_lines(st)
    if after_lines != before_lines or len(after_lines) != 8:
        raise AssertionError(f"challenge lines changed while mod absent:\n{before_lines}\n---\n{after_lines}")
    need_ach_line(st, "zzprobe.other")
    say("ok 17: absent challenge mod save lines preserved when another mod saves")

def main():
    say(f"work dir: {WORK}")
    build_mock()
    test_libretro()
    test_owner_cleanup()
    test_nes_features()
    test_nes_pixels()
    test_nes_clear_refresh()
    test_nes_input()
    test_fds_switch()
    test_n64_sw()
    test_n64_hw()
    test_missing_files()
    test_all8()
    test_standalone()
    test_live_reload()
    test_live_absent()
    say(f"ALL CHALLENGE TESTS PASSED ({WORK})")

if __name__ == "__main__":
    try:
        main()
    except Exception:
        print(f"test artifacts kept in {WORK}", flush=True)
        raise
    else:
        shutil.rmtree(WORK, ignore_errors=True)
