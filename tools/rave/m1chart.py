"""m1chart.py FOLDER OUTDIR [SECONDS SECONDS ...]: the five songs of the first game's Lemur Rave as beat map files (format: beatmap.py).

FOLDER = what the launcher makes (first-game-rave). The songs are not read from the scripts but played: the script machine (tools/test/mad1vm.c, without
the game) runs every song on every difficulty and says which button appears when. A note is due one second after its picture is there.
The lengths of the recordings (only the time left matters to the scripts) come from the folder's Waterhole.kit."""
import os, re, struct, subprocess, sys, tempfile
sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'mad1')]
import beatmap
from concurrent.futures import ThreadPoolExecutor
TITLES = ['Softcore Surge', 'Salvarsan', 'Miranda de Lado', 'A Go Go', 'Peppermint']
HERE = os.path.dirname(os.path.abspath(__file__)); BUTTON = {'X': 'X', 'Circle': 'O', 'Square': 'S', 'Triangle': 'T'}


def lengths(kit):
    d = open(kit, 'rb').read(); o = 8; r = {}
    while o + 56 <= len(d):
        z, = struct.unpack_from('<I', d, o + 4); n = d[o + 8:o + 56].split(b'\0')[0].decode('latin1')
        if d[o:o + 4] == b'SND ' and 'rave_music_0' in n.lower():
            rate, ch, kind = struct.unpack_from('<3I', d, o + 56); r[int(re.search(r'rave_music_0(\d)', n.lower())[1])] = ((z - 12) // 36 * 64 // ch if kind else (z - 12) // 2 // ch) / rate
        o += 56 + z
    return r


def play(vm, folder, song, diff, length):
    keys = ['3:x', '4:x'] + ['%.2f:down' % (4.4 + .3 * i) for i in range(song - 1)] + ['7:x'] + ['%.2f:down' % (7.4 + .3 * i) for i in range(diff)] + ['9:x', '10:x']
    out = subprocess.run([vm, 'Waterhole', str(int(length + 25)), *keys, 'auto=1000', *('player_has_rave_song_%d?=1' % i for i in (1, 2, 3))], capture_output=True, text=True, errors='replace',
                         env={**os.environ, 'MAD1_LEVELS': folder, 'MAD1_SONG': '%.4f' % length, 'MAD1_VARS': 'GameDifficulty;current_song'}).stdout
    t0 = re.search(r'^ *([\d.]+) sound Rave_Music_0\d', out, re.M); v = dict(re.findall(r'^(GameDifficulty|current_song) = (\d+)', out, re.M))
    if not t0: raise SystemExit('song %d did not begin: %s' % (song, v))
    return int(v['GameDifficulty']), [(float(a) + 1 - float(t0[1]), BUTTON[b]) for a, b in re.findall(r'^ *([\d.]+) \+ sprite SP_Note_(X|Circle|Square|Triangle)#', out, re.M)]


if __name__ == '__main__':
    folder, outdir = sys.argv[1:3]; os.makedirs(outdir, exist_ok=True); L = lengths(folder + '/Waterhole.kit'); L.update({i + 1: float(x) for i, x in enumerate(sys.argv[3:])})
    from script_read import scripts
    sc = {n: s for n, s in scripts(open(folder + '/Waterhole.stream', 'rb').read())}
    music = {n: int(re.search(r'Rave_Music_0(\d)', '\n'.join(sc['DG_Rave_Song_%02d.AI' % n].t[1]))[1]) for n in range(1, 6)}          # song 4 plays recording 5 and the other way round
    with tempfile.TemporaryDirectory() as tmp:
        vm = tmp + '/mad1vm'; subprocess.run(['cc', '-O1', '-w', '-o', vm, HERE + '/../test/mad1vm.c', '-lm'], check=True)
        jobs = [(n, d) for n in range(1, 6) for d in range(3)]
        with ThreadPoolExecutor(3) as ex: res = dict(zip(jobs, ex.map(lambda j: play(vm, folder, *j, L[music[j[0]]]), jobs)))
    for n in range(1, 6):
        s = sc['DG_Rave_Song_%02d.AI' % n]; t = [s.text(k) for k, r in enumerate(s.r) if r[0] and not r[1] & 64]
        bpm = next(float(m[1]) for m in (re.search(r'\$time between beats = \(\$time between beats / ([\d.]+)\)', x) for x in t) if m)
        step = 15 / bpm; first = min(x[1][0][0] for (k, _), x in res.items() if k == n and x[1]); far = 0
        if max(abs((at - first) / step - round((at - first) / step)) for (k, _), x in res.items() if k == n for at, _ in x[1]) > .3: step /= 2          # notes between the quarter beats
        m = beatmap.Map(title=TITLES[n - 1], sound='Rave_Music_%02d' % music[n], kind='mad1', length=L[music[n]], start=first, step=step)
        for (k, d), (dd, notes) in res.items():
            if k != n: continue
            seen = seen | {dd} if d else {dd}          # the menu begins on the second one and goes round
            for at, b in notes: q = round((at - first) / step); far = max(far, abs(at - first - q * step)); m.add(q, dd - 1, b)
        if seen != {1, 2, 3}: raise SystemExit('song %d: difficulties %s' % (n, seen))
        m.save('%s/song%d.beat' % (outdir, n)); print(m.summary(), '| off the grid by at most %.0f ms' % (far * 1000))
