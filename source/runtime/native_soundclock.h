/* Scenes follow the position of their sound (igChannel::getPosition, igAudio 0x3270), and FMOD moves that on only once per mixed block of 1024 samples: 21 or 43 ms. So all figures of a scene
 * moved about 30 times a second at any frame rate. Here the position runs on evenly between two blocks (source/patches/igAudio.position.edit). It stays a little behind the real one and never
 * ahead: no script sees a sound over before it is, and what is heard is behind by the output's buffer anyway. MAD2_SOUND_CLOCK=0: as shipped. */
#ifndef NATIVE_SOUNDCLOCK_H
#define NATIVE_SOUNDCLOCK_H
#define SC_BEHIND 45.0          /* ms: two blocks at 48000 Hz */
u32 mad2_sound_position(u32 chan, u32 pos)
{
    static struct { u32 chan, pos; double at, last, s, rate; } t[64], *e = NULL; static int on = -1; int i, old = 0; double n, want, ran;
    if (on < 0) { const char *v = getenv("MAD2_SOUND_CLOCK"); on = !(v && *v == '0'); }
    if (!on || !chan) return pos;
    n = mad2_t60_now() * 1000; for (i = 0; i < 64; i++) { if (t[i].chan == chan) break; if (t[i].last < t[old].last) old = i; } e = &t[i < 64 ? i : old];
    if (i == 64 || pos < e->pos || pos > e->pos + 250 || n - e->last > 250) { e->chan = chan; e->pos = pos; e->at = e->last = n; e->s = pos; e->rate = 1; return pos; }      /* another sound, a jump, or nobody asked for a while */
    if (pos != e->pos) { double r = n - e->at > 5 ? (pos - e->pos) / (n - e->at) : e->rate; if (r > .2 && r < 5) e->rate += (r - e->rate) * .1; e->pos = pos; e->at = n; }          /* a sound may run faster or slower */
    ran = (n - e->at) * e->rate; if (ran > SC_BEHIND) ran = SC_BEHIND;
    want = e->pos + ran - SC_BEHIND * e->rate; { double d = n - e->last, s = e->s + d * e->rate + (want - e->s) * (d < 100 ? d * .008 : .8); if (s < pos - 3 * SC_BEHIND) s = pos - 3 * SC_BEHIND; if (s > pos) s = pos; if (s > e->s) e->s = s; }
    e->last = n; return (u32)(e->s + .5) < pos ? (u32)(e->s + .5) : pos;
}
#endif
