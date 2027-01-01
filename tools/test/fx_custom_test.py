#!/usr/bin/env python3
"""Headless check of mod-authored picture filters: registration, HLSL compilation, errors,
chaining with built-ins, pixel output, reload/unload cleanup and live Mods-page cleanup.
Runs the retail recomp on the title screen with scratch saves/mods through tools/test/run_game.sh.
Needs the game folder (GD or the default), gamescope, Pillow and X11 libXtst (for the Mods page)."""
import ctypes, glob, os, re, shutil, subprocess, sys, tempfile, threading, time
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent.parent
RUN = ROOT / "tools" / "test" / "run_game.sh"
WORK = Path(tempfile.mkdtemp(prefix="mad2-fxmods-"))

PROBE = r'''local mod = { id = "fxprobe", name = "FX Probe", version = "1.0" }
local function log(s) modloader.log("fxprobe: " .. s) end
local function names()
  local t, c = fx.names(), {}
  for _, v in ipairs(t) do if v:find("^fxprobe%.") then c[#c + 1] = v end end
  table.sort(c); return table.concat(c, ",")
end
local half = [[float4 fx_main(float2 uv : TEXCOORD0) : COLOR {
  float3 c = PIC(uv);
  float4 prev = tex2Dlod(s1, float4(uv, 0, 0));
  float k = a.x + 0.0 * (t.x + dst.x + src.x + prev.x);
  return float4(saturate(c * k + b.rgb), 1);
}]]
local ok, err = pcall(fx.define, "fxprobe.bad", [[float4 fx_main(float2 uv : TEXCOORD0) : COLOR { return not valid; }]])
log("bad compile ok=" .. tostring(ok) .. " err=" .. tostring(err))
local ok2, err2 = pcall(fx.define, "other.bad", half)
log("bad ns ok=" .. tostring(ok2) .. " err=" .. tostring(err2))
local ok3, err3 = pcall(fx.define, "fxprobe.bad name", half)
log("bad name ok=" .. tostring(ok3) .. " err=" .. tostring(err3))
local oki, erri = pcall(fx.define, "fxprobe.inc", "#include \"other.hlsl\"\nfloat4 fx_main(float2 uv : TEXCOORD0) : COLOR { return float4(1,1,1,1); }")
log("include ok=" .. tostring(oki) .. " err=" .. tostring(erri))
local okr, errr = pcall(fx.define, "fxprobe.temp", [[float4 fx_main(float2 uv : TEXCOORD0) : COLOR { return float4(1,0,0,1); }]])
local okr2, errr2 = pcall(fx.define, "fxprobe.temp", [[float4 fx_main(float2 uv : TEXCOORD0) : COLOR { return float4(0,1,0,1); }]])
log("redefine temp=" .. tostring(okr) .. "/" .. tostring(okr2) .. " err=" .. tostring(errr) .. "/" .. tostring(errr2))
local ok4, err4 = pcall(fx.define, "fxprobe.half", half)
log("define half ok=" .. tostring(ok4) .. " err=" .. tostring(err4) .. " names=" .. names())
local ok5, err5 = pcall(fx.define, "fxprobe.copy", [[float4 fx_main(float2 uv : TEXCOORD0) : COLOR { OUT(tex2Dlod(s0, float4(uv, 0, 0)).rgb * a.w + b.rgb); }]])
log("define copy ok=" .. tostring(ok5) .. " err=" .. tostring(err5) .. " names=" .. names())
local okt, errt = pcall(fx.define, "fxprobe.temp", [[float4 fx_main(float2 uv : TEXCOORD0) : COLOR { return float4(0, 0, 0, 1); }]])
log("temp define ok=" .. tostring(okt) .. " err=" .. tostring(errt))
log("undefine temp=" .. tostring(fx.undefine("fxprobe.temp")) .. " again=" .. tostring(fx.undefine("fxprobe.temp")) .. " names=" .. names())
function mod.init()
  local many = {}
  for i = 1, 17 do many[i] = { "invert", 0 } end
  local okm, errm = pcall(fx.set, many)
  log("too many ok=" .. tostring(okm) .. " err=" .. tostring(errm))
  local oku, erru = pcall(fx.set, { { "fxprobe.nope" } })
  log("unknown ok=" .. tostring(oku) .. " err=" .. tostring(erru))
  local okc, errc = pcall(fx.set, {
    { "tint", 1, 1, 1, 0, 1, 0, 0, 1 },
    { "fxprobe.half", 0.5, 0, 0, 0, 0, 0.5, 0, 0 },
    { "invert", 1 },
  })
  log("set chain ok=" .. tostring(okc) .. " err=" .. tostring(errc))
end
function mod.on_unload() log("unload") end
return mod
'''

WATCH = r'''local mod = { id = "fxwatch", name = "FX Watch", version = "1.0" }
local function log(s) modloader.log("fxwatch: " .. s) end
local function has(name)
  for _, v in ipairs(fx.names()) do if v == name then return true end end
  return false
end
local n, last, tried_missing = 0, nil, false
function mod.init()
  log("init has_half=" .. tostring(has("fxprobe.half")))
  local ok, err = pcall(fx.define, "fxprobe.half", [[float4 fx_main(float2 uv : TEXCOORD0) : COLOR { OUT(1); }]])
  log("steal ok=" .. tostring(ok) .. " err=" .. tostring(err))
  local ok2, err2 = pcall(fx.undefine, "fxprobe.half")
  log("undef other ok=" .. tostring(ok2) .. " err=" .. tostring(err2))
  local okt, errt = pcall(fx.define, "fxwatch.own", [[float4 fx_main(float2 uv : TEXCOORD0) : COLOR { return float4(0.5, 0.5, 0.5, 1); }]])
  log("own define ok=" .. tostring(okt) .. " err=" .. tostring(errt) .. " own_undef=" .. tostring(fx.undefine("fxwatch.own")))
end
function mod.on_frame(dt)
  n = n + 1
  if n % 30 ~= 0 then return end
  local h = has("fxprobe.half")
  if h ~= last then
    last = h; log("has_half=" .. tostring(h))
    if not h and not tried_missing then
      tried_missing = true
      local ok, err = pcall(fx.set, { { "fxprobe.half", 1 } })
      log("set missing ok=" .. tostring(ok) .. " err=" .. tostring(err))
    end
  end
  if n % 120 == 0 then log("probe has_half=" .. tostring(h)) end
end
return mod
'''

def write_file(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text)

def make_mods():
    d = WORK / "mods"
    (d / "data").mkdir(parents=True, exist_ok=True)
    write_file(d / "fxprobe.lua", PROBE)
    write_file(d / "fxwatch.lua", WATCH)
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
    t_start = time.time(); disp = None
    while time.time() - t_start < 30 and not disp:
        disp = find_display(marker)
        if not disp: time.sleep(0.1)
    if not disp: return
    t0 = time.time()
    x11 = ctypes.CDLL("libX11.so.6"); xt = ctypes.CDLL("libXtst.so.6")
    x11.XOpenDisplay.restype = ctypes.c_void_p
    d = ctypes.c_void_p(x11.XOpenDisplay(disp.encode()))
    if not d.value: return
    def click(x, y):
        xt.XTestFakeMotionEvent(d, -1, x, y, 0); x11.XFlush(d); time.sleep(0.1)
        xt.XTestFakeButtonEvent(d, 1, 1, 0); x11.XFlush(d); time.sleep(0.08)
        xt.XTestFakeButtonEvent(d, 1, 0, 0); x11.XFlush(d)
    for act in actions:
        delay = t0 + act[0] - time.time()
        if delay > 0: time.sleep(delay)
        if act[1] == "click": click(act[2], act[3])
        elif act[1] == "write": Path(act[2]).write_text(act[3])

def run_game(name, secs, mods, menu=None, extra=None):
    out = WORK / f"run-{name}"
    env = {**os.environ, "OUT": str(out), "MODS": str(mods), "MODS_ON": "all", "SIZE": "640x360" if menu is None else "1280x720"}
    if extra: env.update(extra)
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

def main():
    print(f"work dir: {WORK}")
    mods = make_mods()
    builtin = len(re.findall(r'\{ "[a-z]+", mad2_fx_', (ROOT / "source" / "runtime" / "native_fx_shaders.h").read_text()))

    # 1. registration errors, fx.names, built-in + custom chain and pixel outcome
    r1, log = run_game("chain", 4, mods, extra={"MAD2_MENU": "0", "AT": "180"})
    need(log,
         'fxprobe: bad compile ok=false err=fx.define: "fxprobe.bad": compile failed:',
         'fxprobe: bad ns ok=false err=fx.define: "other.bad": name must begin with the mod id followed by a dot',
         'fxprobe: bad name ok=false err=fx.define: "fxprobe.bad name": name must be 1..70 characters without spaces, tabs, newlines or #',
         'fxprobe: include ok=false err=fx.define: "fxprobe.inc": #include is not allowed in a mod filter',
         "fxprobe: redefine temp=true/true err=nil/nil",
         "fxprobe: define half ok=true err=nil names=fxprobe.half",
         "fxprobe: define copy ok=true err=nil names=fxprobe.copy,fxprobe.half,fxprobe.temp",
         "fxprobe: temp define ok=true err=nil",
         "fxprobe: undefine temp=true again=false names=fxprobe.copy,fxprobe.half",
         "fxprobe: too many ok=false err=fx.set: too many filters in the chain (at most 16)",
         'fxprobe: unknown ok=false err=fx.set: no filter "fxprobe.nope"',
         "fxprobe: set chain ok=true err=nil",
         "fxwatch: init has_half=true",
         'fxwatch: steal ok=false err=fx.define: "fxprobe.half": name must begin with the mod id followed by a dot',
         'fxwatch: undef other ok=false err=fx.undefine: "fxprobe.half": filter "fxprobe.half" belongs to another mod',
         "fxwatch: own define ok=true err=nil own_undef=true")
    shots = sorted((r1 / "shots").glob("bb-dump-*.ppm"))
    if len(shots) != 1:
        raise AssertionError(f"expected one screenshot, got {shots}")
    im = Image.open(shots[0]).convert("RGB")
    px = list(im.get_flattened_data()) if hasattr(im, "get_flattened_data") else list(im.getdata())
    bad = [p for p in px if not (125 <= p[0] <= 130 and 125 <= p[1] <= 130 and abs(p[0] - p[1]) <= 2 and p[2] >= 253)]
    if bad:
        from collections import Counter
        raise AssertionError(f"custom chain pixel mismatch: {len(bad)}/{len(px)} bad, top={Counter(px).most_common(4)}")
    print("ok 1: define/errors/names/chain/pixels (built-ins=%d, all %d pixels matched)" % (builtin, len(px)))

    # 2. live disable/enable and failed reload clean up definitions and active filters
    invalid = WORK / "broken.lua"; write_file(invalid, "local = broken\n")
    actions = [
        (2.0, "click", 250, 152),                 # Mods category
        (3.0, "click", 460, 269),                 # disable fxprobe
        (4.5, "click", 460, 269),                 # enable fxprobe
        (5.5, "write", str(mods / "fxprobe.lua"), invalid.read_text()),
        (5.8, "click", 967, 269),                 # broken reload must keep old
    ]
    r2, log = run_game("live", 9, mods, menu=actions)
    need(log,
         "fxprobe disabled (live unloaded)",
         "fxwatch: has_half=false",
         'fxwatch: set missing ok=false err=fx.set: no filter "fxprobe.half"',
         "fxprobe: unload",
         "fxprobe enabled (live reloaded)",
         "fxwatch: has_half=true",
         "fxprobe reload failed (kept previous)")
    # failed reload must not drop the active registration or unload again
    tail = log[log.index("fxprobe reload failed (kept previous)"):]
    if "fxprobe: unload" in tail:
        raise AssertionError("failed reload unloaded the previous filter definition")
    if "fxprobe: define half ok=true" not in tail and "fxwatch: probe has_half=true" not in tail:
        # after failure the definition must still be listed by later probes
        if not re.search(r"fxwatch: probe has_half=true", tail):
            raise AssertionError("no post-reload proof that the custom filter survived")
    print("ok 2: live disable/enable and failed reload cleanup")
    print(f"ALL FX CUSTOM TESTS PASSED ({WORK})")

if __name__ == "__main__":
    try:
        main()
    except Exception:
        print(f"test artifacts kept in {WORK}")
        raise
    else:
        shutil.rmtree(WORK, ignore_errors=True)
