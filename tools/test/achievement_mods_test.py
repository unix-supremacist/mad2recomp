#!/usr/bin/env python3
"""Headless check of mod-authored achievements: namespacing, ownership, reload/unload, persistence.
Runs the retail recomp on the title screen with scratch saves/mods through tools/test/run_game.sh.
Needs the game folder (GD), gamescope and X11 libXtst (for the Mods page clicks)."""
import ctypes, glob, os, re, shutil, subprocess, sys, tempfile, threading, time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
RUN = ROOT / "tools" / "test" / "run_game.sh"
WORK = Path(tempfile.mkdtemp(prefix="mad2-achmods-"))

PROBE = r'''local mod = { id = "achprobe", name = "Probe", version = "1.0" }
local function log(f) modloader.log("achprobe: " .. f) end
local function readf(name)
  local f = io.open(modloader.data_path(name), "r")
  if not f then return "" end
  local s = f:read("*a") or ""; f:close(); return (s:gsub("%s+$", ""))
end
local meta = readf("meta.txt"); if meta == "" then meta = "Meta1" end
local ok, err = pcall(function()
  achievements.define{ id = "achprobe.one", name = meta, text = "Top " .. meta, points = 7, want = 5 }
end)
log("top define ok=" .. tostring(ok) .. " err=" .. tostring(err))
local function report(prefix)
  local a = achievements.get("achprobe.one")
  log(prefix .. " one have=" .. tostring(a.have) .. " want=" .. tostring(a.want) .. " unlocked=" .. tostring(a.unlocked) .. " name=" .. tostring(a.name) .. " text=" .. tostring(a.text))
  local b = achievements.get("achprobe.two")
  log(prefix .. " two have=" .. tostring(b.have) .. " want=" .. tostring(b.want) .. " unlocked=" .. tostring(b.unlocked) .. " name=" .. tostring(b.name))
end
function mod.init()
  log("init meta=" .. meta)
  achievements.define{ id = "achprobe.two", name = "Second " .. meta, text = "Second text", points = 3, want = 2 }
  report("init")
  local cmd = readf("cmd.txt")
  if cmd == "unlock" then
    log("unlock1=" .. tostring(achievements.unlock("achprobe.one")) .. " unlock1b=" .. tostring(achievements.unlock("achprobe.one")))
  elseif cmd == "p1" then
    log("progress1=" .. tostring(achievements.progress("achprobe.two", 1)))
  elseif cmd == "p2" then
    log("progress2=" .. tostring(achievements.progress("achprobe.two", 2)))
    log("two unlocked=" .. tostring(achievements.get("achprobe.two").unlocked))
  end
end
function mod.on_unload() log("unload") end
return mod
'''

WATCH = r'''local mod = { id = "achwatch", name = "Watch", version = "1.0" }
local function log(f) modloader.log("achwatch: " .. f) end
local last = "?"
local n = 0
local function list_has(id)
  for _, v in ipairs(achievements.list()) do if v == id then return true end end
  return false
end
function mod.init()
  local ok, a = pcall(achievements.get, "achprobe.one")
  log("init get ok=" .. tostring(ok) .. " name=" .. tostring(ok and a and a.name or a))
  local ga = achievements.get("new_york_or_bust")
  log("game_ach name=" .. tostring(ga.name) .. " points=" .. tostring(ga.points) .. " unlocked=" .. tostring(ga.unlocked))
  local ok2, err2 = pcall(achievements.define, { id = "achprobe.one", name = "Steal", text = "x" })
  log("steal define ok=" .. tostring(ok2) .. " err=" .. tostring(err2))
  local ok3, err3 = pcall(achievements.unlock, "new_york_or_bust")
  log("game unlock ok=" .. tostring(ok3) .. " err=" .. tostring(err3))
  local ok4, err4 = pcall(achievements.define, { id = "bad id", name = "Bad", text = "x" })
  log("bad define ok=" .. tostring(ok4) .. " err=" .. tostring(err4))
  local ok5, err5 = pcall(achievements.define, { id = "achwatch.mine", name = "Watch", text = "Watch text", points = 1, want = 0 })
  log("own define ok=" .. tostring(ok5) .. " err=" .. tostring(err5))
  local list = achievements.list(); local count = 0
  for _ in pairs(list) do count = count + 1 end
  log("list count=" .. tostring(count))
end
function mod.on_frame(dt)
  n = n + 1
  if n % 45 ~= 0 then return end
  local ok, a = pcall(achievements.get, "achprobe.one")
  local s = ok and ("live:" .. tostring(a.name) .. ":" .. tostring(a.unlocked or "nil") .. ":" .. tostring(a.have)) or "missing"
  if s ~= last then
    last = s
    log("probe " .. s .. " listed=" .. tostring(list_has("achprobe.one")))
    if s == "missing" then
      local uok, uerr = pcall(achievements.unlock, "achprobe.one")
      local gok, gerr = pcall(achievements.get, "achprobe.one")
      log("stale unlock ok=" .. tostring(uok) .. " err=" .. tostring(uerr) .. " get ok=" .. tostring(gok) .. " err=" .. tostring(gerr))
    end
  end
end
return mod
'''

TRIGGER = r'''local mod = { id = "savetrigger", name = "Save Trigger", version = "1.0" }
function mod.init()
  achievements.define{ id = "savetrigger.x", name = "Trigger", text = "Trigger save", points = 1 }
  local n = achievements.unlock("savetrigger.x")
  modloader.log("savetrigger: unlocked=" .. tostring(n))
end
return mod
'''

def write_file(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text)

def make_mods(name, include_probe=True, include_trigger=False):
    d = WORK / name
    (d / "data").mkdir(parents=True, exist_ok=True)
    if include_probe:
        write_file(d / "achprobe.lua", PROBE)
        write_file(d / "achwatch.lua", WATCH)
    if include_trigger:
        write_file(d / "savetrigger.lua", TRIGGER)
    return d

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

def run_menu_actions(marker, actions):
    """actions: [(t, kind, value, ...)] from the moment the game process is seen."""
    t_start = time.time()
    disp = None
    while time.time() - t_start < 30 and not disp:
        disp = find_display(marker)
        if not disp:
            time.sleep(0.1)
    if not disp:
        return
    t0 = time.time()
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
        at = act[0]
        delay = t0 + at - time.time()
        if delay > 0:
            time.sleep(delay)
        kind = act[1]
        if kind == "click":
            click(act[2], act[3])
        elif kind == "write":
            Path(act[2]).write_text(act[3])

def run_game(name, secs, mods, saves=None, menu=None):
    out = WORK / f"run-{name}"
    env = {**os.environ, "OUT": str(out), "MODS": str(mods), "MODS_ON": "all", "SIZE": "1280x720"}
    if saves is not None:
        env["SAVES"] = str(saves)
    if menu is not None:
        env["MAD2_MENU_OPEN"] = "1"
    marker = str(out / name / "saves")
    th = None
    if menu:
        th = threading.Thread(target=run_menu_actions, args=(marker, menu), daemon=True)
        th.start()
    r = subprocess.run([str(RUN), name, "title", str(secs)], cwd=ROOT, env=env, capture_output=True, text=True, timeout=secs + 40)
    if r.returncode != 0:
        raise RuntimeError(f"run_game failed: {r.stdout}\n{r.stderr}")
    log = (out / name / "log").read_text(errors="replace")
    if "CRASH" in log:
        raise RuntimeError(f"crash in {name}:\n" + log[:2000])
    return out / name, log

def need(log, *subs):
    for s in subs:
        if s not in log:
            raise AssertionError(f"missing from log: {s!r}")
    return log

def save_text(run):
    p = run / "saves" / "achievements.txt"
    if not p.exists():
        raise AssertionError(f"no achievements.txt at {p}")
    return p.read_text()

def save_lines(run):
    return save_text(run)

def main():
    print(f"work dir: {WORK}")
    native = len(re.findall(r"^[AM]\(", (ROOT / "source" / "runtime" / "native_achlist.h").read_text(), re.M))
    mods = make_mods("mods")
    write_file(mods / "data" / "meta.txt", "Meta1")
    write_file(mods / "data" / "cmd.txt", "unlock")

    # 1. define, query, unlock (idempotent), validation, native unchanged, save
    r1, log = run_game("one", 7, mods)
    need(log,
         "achprobe: top define ok=true err=nil",
         "achprobe: init one have=0 want=5 unlocked=nil name=Meta1 text=Top Meta1",
         'mad2-ach: unlocked "Meta1" (a mod)',
         "achprobe: unlock1=true unlock1b=false",
         "achwatch: init get ok=true name=Meta1",
         "achwatch: game_ach name=New York or Bust points=25 unlocked=nil",
         'achwatch: steal define ok=false err=achievements.define: "achprobe.one": id must begin with the mod id followed by a dot',
         'achwatch: game unlock ok=false err=achievements: "new_york_or_bust" is the game\'s own',
         'achwatch: bad define ok=false err=achievements.define: "bad id": id must be 1..70 characters without spaces, tabs, newlines or #',
         "achwatch: own define ok=true err=nil",
         f"achwatch: list count={native + 3}",
         "achwatch: probe live:Meta1:")
    txt = save_text(r1)
    m = re.search(r"^achprobe\.one\t(\d+)\t5\t5\t0$", txt, re.M)
    if not m:
        raise AssertionError("achprobe.one line wrong: " + txt)
    one_ts = m.group(1)
    if not re.search(r"^achprobe\.two\t0\t0\t2\t0$", txt, re.M):
        raise AssertionError("achprobe.two initial line wrong: " + txt)
    if re.search(r"^achwatch\.mine\t", txt, re.M):
        raise AssertionError("zero-want no-progress achievement should not be saved: " + txt)
    print("ok 1: define/query/unlock/validation/natives/persistence")

    # 2. restart: unlocked state and metadata update survive
    write_file(mods / "data" / "meta.txt", "Meta2")
    write_file(mods / "data" / "cmd.txt", "p1")
    r2, log = run_game("two", 7, mods, saves=r1 / "saves")
    need(log,
         f"achprobe: init one have=5 want=5 unlocked={one_ts} name=Meta2 text=Top Meta2",
         "achprobe: init two have=0 want=2 unlocked=nil name=Second Meta2",
         "achprobe: progress1=1",
         "achwatch: probe live:Meta2:")
    txt = save_text(r2)
    if not re.search(r"^achprobe\.one\t" + one_ts + r"\t5\t5\t0$", txt, re.M) or not re.search(r"^achprobe\.two\t0\t1\t2\t0$", txt, re.M):
        raise AssertionError("save after progress wrong: " + txt)
    print("ok 2: restart preserves unlock/progress and updates metadata")

    # 3. absent mod: another mod rewrites the file; old lines stay byte-for-byte
    trig = make_mods("trigger", include_probe=False, include_trigger=True)
    r3, log = run_game("three", 7, trig, saves=r2 / "saves")
    need(log, "savetrigger: unlocked=true")
    txt = save_text(r3)
    if f"achprobe.one\t{one_ts}\t5\t5\t0" not in txt or "achprobe.two\t0\t1\t2\t0" not in txt or "savetrigger.x\t" not in txt:
        raise AssertionError("absent-mod lines lost: " + txt)
    print("ok 3: absent-mod lines preserved")

    # 4. mod returns: state recovered, progress completion unlocks
    write_file(mods / "data" / "meta.txt", "Meta3")
    write_file(mods / "data" / "cmd.txt", "p2")
    r4, log = run_game("four", 7, mods, saves=r3 / "saves")
    need(log,
         f"achprobe: init one have=5 want=5 unlocked={one_ts} name=Meta3 text=Top Meta3",
         "achprobe: init two have=1 want=2 unlocked=nil name=Second Meta3",
         "achprobe: progress2=2",
         'mad2-ach: unlocked "Second Meta3" (progress)',
         "achprobe: two unlocked=",
         "achwatch: probe live:Meta3:")
    txt = save_text(r4)
    m2 = re.search(r"^achprobe\.two\t(\d+)\t2\t2\t0$", txt, re.M)
    if not m2 or m2.group(1) == "0" or f"achprobe.one\t{one_ts}\t5\t5\t0" not in txt or "savetrigger.x\t" not in txt:
        raise AssertionError("save after recovery wrong: " + txt)
    print("ok 4: returning mod recovers state; completion unlocks and saves")

    # 5. live Mods page: reload metadata, disable (stale lookups fail), enable, failed reload keeps old
    write_file(mods / "data" / "meta.txt", "ReloadA")
    write_file(mods / "data" / "cmd.txt", "")
    invalid = WORK / "broken.lua"
    write_file(invalid, "local = broken\n")
    actions = [
        (2.0, "click", 250, 152),                 # Mods category
        (2.5, "write", str(mods / "data" / "meta.txt"), "ReloadB"),
        (2.9, "click", 967, 269),                 # Reload achprobe
        (3.8, "click", 460, 269),                 # disable achprobe
        (4.8, "click", 460, 269),                 # enable achprobe
        (5.6, "write", str(mods / "achprobe.lua"), invalid.read_text()),
        (5.9, "click", 967, 269),                 # broken reload must keep old
    ]
    r5, log = run_game("five", 8, mods, saves=r4 / "saves", menu=actions)
    need(log,
         f"achprobe: init one have=5 want=5 unlocked={one_ts} name=ReloadA text=Top ReloadA",
         "achprobe: unload",
         "achprobe: init meta=ReloadB",
         f"achprobe: init one have=5 want=5 unlocked={one_ts} name=ReloadB text=Top ReloadB",
         "achprobe reloaded (enabled) [Probe]",
         "achwatch: probe live:ReloadB:" + one_ts + ":5 listed=true",
         "achprobe disabled (live unloaded)",
         "achwatch: probe missing listed=false",
         'achwatch: stale unlock ok=false err=achievements: no "achprobe.one" get ok=false err=achievements: no "achprobe.one"',
         "achprobe enabled (live reloaded)",
         "achprobe reload failed (kept previous)")
    # failed reload must not drop the active registrations or run on_unload
    tail = log[log.index("achprobe reload failed (kept previous)"):]
    if "achprobe: unload" in tail:
        raise AssertionError("failed reload unloaded old definition")
    txt = save_text(r5)
    if f"achprobe.one\t{one_ts}\t5\t5\t0" not in txt or not re.search(r"^achprobe\.two\t\d+\t2\t2\t0$", txt, re.M) or "savetrigger.x\t" not in txt:
        raise AssertionError("save after live events wrong: " + txt)
    print("ok 5: live reload/unload/failed reload")
    print(f"ALL ACHIEVEMENT MOD TESTS PASSED ({WORK})")

if __name__ == "__main__":
    try:
        main()
    except Exception:
        print(f"test artifacts kept in {WORK}")
        raise
    else:
        shutil.rmtree(WORK, ignore_errors=True)
