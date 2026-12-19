"""Drives the radio-mode calls (ratings, play events, stations) through the real
libvlc + medialibrary plugin, in a throw-away profile, the way the interfaces do.
Usage: test-radio.py <extracted AppDir> <vlc_media_library.h>"""
import ctypes, os, re, sys, tempfile, time

app, header = sys.argv[1], sys.argv[2]
prof = tempfile.mkdtemp(prefix="ljt-radio-")
for k in ("HOME", "XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_CACHE_HOME"):
    os.environ[k] = prof
os.environ["LD_LIBRARY_PATH"] = f"{app}/usr/lib"
os.environ["VLC_PLUGIN_PATH"] = f"{app}/usr/lib/vlc/plugins"
os.environ["VLC_DATA_PATH"] = f"{app}/usr/share/vlc"

# The control numbers come from the header, so the test can't drift from it.
src = open(header).read()
body = src[src.index("enum vlc_ml_control"):]
body = re.sub(r"/\*.*?\*/", "", body[:body.index("\n};")], flags=re.S)
C = {n: i for i, n in enumerate(re.findall(r"^\s*(VLC_ML_[A-Z_0-9]+)\s*,", body, flags=re.M))}

core = ctypes.CDLL(f"{app}/usr/lib/libvlccore.so.9", mode=ctypes.RTLD_GLOBAL)
lib = ctypes.CDLL(f"{app}/usr/lib/libvlc.so.12")
lib.libvlc_new.restype = ctypes.c_void_p
args = [b"vlc", b"--media-library", b"--no-video", b"--no-audio", b"-I", b"none"]
argv = (ctypes.c_char_p * len(args))(*args)
inst = lib.libvlc_new(len(args), argv)
assert inst, "libvlc_new failed"
libvlc = ctypes.c_void_p.from_address(inst).value
core.vlc_ml_instance_get.restype = ctypes.c_void_p
core.vlc_ml_instance_get.argtypes = [ctypes.c_void_p]
ml = core.vlc_ml_instance_get(libvlc)
assert ml, "no medialibrary instance"
core.vlc_ml_control.restype = ctypes.c_int

class Station(ctypes.Structure):
    _fields_ = [("id", ctypes.c_int64), ("name", ctypes.c_char_p),
                ("filter", ctypes.c_char_p), ("builtin", ctypes.c_bool),
                ("pieces", ctypes.c_int64), ("played", ctypes.c_int64)]
class Event(ctypes.Structure):
    _fields_ = [("id", ctypes.c_int64), ("media", ctypes.c_int64), ("work", ctypes.c_int64),
                ("station", ctypes.c_int64), ("ts", ctypes.c_int64),
                ("hour", ctypes.c_uint8), ("weekday", ctypes.c_uint8), ("month", ctypes.c_uint8),
                ("weather", ctypes.c_uint8), ("warmth", ctypes.c_uint8), ("device", ctypes.c_uint8), ("mood", ctypes.c_uint8),
                ("action", ctypes.c_int), ("fraction", ctypes.c_float),
                ("media_title", ctypes.c_char_p), ("work_title", ctypes.c_char_p)]

fails = []
def check(label, ok, extra=""):
    print(("ok   " if ok else "FAIL ") + label + (f"  {extra}" if extra and not ok else ""))
    if not ok:
        fails.append(label)

def ctl(name, *a):
    return core.vlc_ml_control(ctypes.c_void_p(ml), C[name], *a)

def stations():
    out = ctypes.c_void_p()
    rc = ctl("VLC_ML_STATIONS_LIST", ctypes.byref(out))
    if rc != 0:
        return None
    n = ctypes.c_size_t.from_address(out.value).value
    off = 8  # items follow the size_t, aligned to 8
    res = []
    for i in range(n):
        s = Station.from_address(out.value + off + i * ctypes.sizeof(Station))
        res.append((s.id, s.name.decode(), s.filter.decode(), s.builtin))
    core.vlc_ml_station_list_release(ctypes.c_void_p(out.value))
    return res

def events(kind, ident, limit=10):
    out = ctypes.c_void_p()
    rc = ctl(kind, ctypes.c_int64(ident), ctypes.c_uint(limit), ctypes.byref(out))
    if rc != 0:
        return None
    n = ctypes.c_size_t.from_address(out.value).value
    res = [Event.from_address(out.value + 8 + i * ctypes.sizeof(Event)) for i in range(n)]
    snap = [(e.media, e.work, e.station, e.action, round(e.fraction, 2),
             (e.media_title or b"").decode(), (e.work_title or b"").decode(), e.device, e.weather, e.mood) for e in res]
    core.vlc_ml_play_event_list_release(ctypes.c_void_p(out.value))
    return snap

# --- stations
st = stations()
check("built-in station present", st is not None and len(st) == 1 and st[0][1] == "Surprise me" and st[0][3], str(st))
sid = ctypes.c_int64(0)
rc = ctl("VLC_ML_STATION_CREATE", b"Baroque", b'{"genre":"Baroque"}', ctypes.byref(sid))
check("create station", rc == 0 and sid.value > 0, f"rc={rc} id={sid.value}")
check("duplicate name refused", ctl("VLC_ML_STATION_CREATE", b"Baroque", b"", ctypes.byref(ctypes.c_int64())) != 0)
st = stations()
check("station listed with filter", st is not None and (sid.value, "Baroque", '{"genre":"Baroque"}', False) in st, str(st))
check("update station", ctl("VLC_ML_STATION_UPDATE", ctypes.c_int64(sid.value), b"Early music", b"") == 0)
check("built-in can't be deleted", ctl("VLC_ML_STATION_DELETE", ctypes.c_int64(st[0][0])) != 0)

# --- the radio on a library without any work: it says so instead of failing
pick = ctypes.c_void_p()
check("empty library: nothing to pick", ctl("VLC_ML_RADIO_NEXT", ctypes.c_int64(0), ctypes.c_int64(0), ctypes.c_int64(0), ctypes.c_int(0), ctypes.byref(pick)) != 0 and not pick.value)
check("unknown station: nothing to pick", ctl("VLC_ML_RADIO_NEXT", ctypes.c_int64(9999), ctypes.c_int64(0), ctypes.c_int64(0), ctypes.c_int(0), ctypes.byref(pick)) != 0)
check("no other recording of an unknown work", ctl("VLC_ML_RADIO_ANOTHER_VERSION", ctypes.c_int64(9999), ctypes.c_int64(1), ctypes.byref(pick)) != 0)

# --- a recording to rate (an external media is enough)
media = ctypes.c_void_p()
rc = ctl("VLC_ML_NEW_EXTERNAL_MEDIA", b"file:///nonexistent/radio-test.flac", ctypes.byref(media))
check("add a media", rc == 0 and media.value, f"rc={rc}")
mid = ctypes.c_int64.from_address(media.value).value

def rating():
    r = ctypes.c_int(-1)
    rc = ctl("VLC_ML_MEDIA_GET_RATING", ctypes.c_int64(mid), ctypes.byref(r))
    return r.value if rc == 0 else None

check("unrated is 0", rating() == 0)
check("set rating 4", ctl("VLC_ML_MEDIA_SET_RATING", ctypes.c_int64(mid), ctypes.c_int(4)) == 0 and rating() == 4)
check("rating 6 refused", ctl("VLC_ML_MEDIA_SET_RATING", ctypes.c_int64(mid), ctypes.c_int(6)) != 0 and rating() == 4)
check("rating on a missing media refused", ctl("VLC_ML_MEDIA_SET_RATING", ctypes.c_int64(99999), ctypes.c_int(3)) != 0)

# --- the declared mood
def mood():
    m, left = ctypes.c_int(-1), ctypes.c_int(-1)
    rc = ctl("VLC_ML_RADIO_GET_MOOD", ctypes.byref(m), ctypes.byref(left))
    return (m.value, left.value) if rc == 0 else None
check("no mood to begin with", mood() == (0, 0), str(mood()))
check("set a mood", ctl("VLC_ML_RADIO_SET_MOOD", ctypes.c_int(3)) == 0)
mm = mood()
check("the mood is kept, and lapses in about three hours",
      mm is not None and mm[0] == 3 and 10700 <= mm[1] <= 10800, str(mm))
check("a mood out of range is refused and changes nothing",
      ctl("VLC_ML_RADIO_SET_MOOD", ctypes.c_int(9)) != 0 and mood()[0] == 3)

# --- play events
rc = ctl("VLC_ML_RECORD_PLAY_EVENT", ctypes.c_int64(mid), ctypes.c_int64(0), ctypes.c_int64(sid.value),
         ctypes.c_int(2), ctypes.c_double(0.4), ctypes.c_int(2))
check("record a skip", rc == 0)
check("bad action refused", ctl("VLC_ML_RECORD_PLAY_EVENT", ctypes.c_int64(mid), ctypes.c_int64(0),
      ctypes.c_int64(0), ctypes.c_int(99), ctypes.c_double(0.4), ctypes.c_int(0)) != 0)
ev = events("VLC_ML_PLAY_EVENTS_OF_MEDIA", mid)
check("events newest first, rating logged too",
      ev is not None and len(ev) == 2 and ev[0][3] == 2 and ev[0][4] == 0.4 and ev[0][2] == sid.value
      and ev[1][3] == 6, str(ev))
check("event remembers where it was played, and no weather without the lookup",
      ev is not None and ev[0][7] == 2 and ev[0][8] == 0, str(ev))
check("event keeps the media title", ev is not None and ev[0][5] != "", str(ev))
check("the event remembers the declared mood", events("VLC_ML_PLAY_EVENTS_OF_MEDIA", mid)[0][9] == 3)

# --- why this piece (needs a real recording: scan a small folder)
import wave
music = os.path.join(prof, "music")
os.makedirs(music)
with wave.open(os.path.join(music, "Sonata.wav"), "wb") as wf:
    wf.setnchannels(1); wf.setsampwidth(2); wf.setframerate(8000)
    wf.writeframes(b"\x00\x00" * 16000)
ctl("VLC_ML_ADD_FOLDER", ("file://" + music).encode())
real = 0
for _ in range(120):
    time.sleep(0.5)
    pk = ctypes.c_void_p()
    if ctl("VLC_ML_RADIO_NEXT", ctypes.c_int64(0), ctypes.c_int64(0), ctypes.c_int64(0),
           ctypes.c_int(1), ctypes.byref(pk)) == 0 and pk.value:
        real = ctypes.cast(pk, ctypes.POINTER(ctypes.c_int64 * 3)).contents[0]  # work id
        class Pick(ctypes.Structure):
            _fields_ = [("work", ctypes.c_int64), ("album", ctypes.c_int64), ("station", ctypes.c_int64),
                        ("title", ctypes.c_char_p), ("nb", ctypes.c_size_t),
                        ("ids", ctypes.POINTER(ctypes.c_int64))]
        pick_s = ctypes.cast(pk, ctypes.POINTER(Pick)).contents
        real_work, real_media = pick_s.work, pick_s.ids[0]
        break
# The library finds folders through /dev/disk/by-uuid and /proc/mounts, which some hosted CI
# runners don't offer; there the scan can't work, so the checks that need a recording are skipped
# (anywhere else a missing scan is a failure).
scanned = bool(real != 0 or pk.value)
if not scanned and os.environ.get("CI"):
    print("skip a scanned recording can be picked (this machine's mounts can't be scanned)")
else:
    check("a scanned recording can be picked", scanned, "folder not scanned in time")
n_events = 3 if scanned else 2
class Factor(ctypes.Structure):
    _fields_ = [("kind", ctypes.c_uint8), ("value", ctypes.c_uint8), ("mult", ctypes.c_double),
                ("c_plays", ctypes.c_uint), ("c_enjoyed", ctypes.c_uint),
                ("g_plays", ctypes.c_uint), ("g_enjoyed", ctypes.c_uint)]
class Explanation(ctypes.Structure):
    _fields_ = [("title", ctypes.c_char_p), ("composer", ctypes.c_char_p), ("genre", ctypes.c_char_p),
                ("stars", ctypes.c_float), ("rated", ctypes.c_uint8), ("never", ctypes.c_bool),
                ("recordings", ctypes.c_uint), ("score_w", ctypes.c_double),
                ("avg_w", ctypes.c_double), ("ctx", ctypes.c_double),
                ("momentum", ctypes.c_double), ("momentum_events", ctypes.c_uint),
                ("finished", ctypes.c_uint), ("skipped", ctypes.c_uint),
                ("up", ctypes.c_uint), ("down", ctypes.c_uint), ("last", ctypes.c_int64),
                ("recent", ctypes.c_void_p), ("nb_factors", ctypes.c_size_t),
                ("factors", ctypes.POINTER(Factor))]
core.vlc_ml_radio_explanation_release.argtypes = [ctypes.c_void_p]
if pk.value:
    ctl("VLC_ML_RECORD_PLAY_EVENT", ctypes.c_int64(real_media), ctypes.c_int64(real_work), ctypes.c_int64(0),
        ctypes.c_int(1), ctypes.c_double(1.0), ctypes.c_int(1))
    why = ctypes.POINTER(Explanation)()
    rc = ctl("VLC_ML_RADIO_EXPLAIN", ctypes.c_int64(real_work), ctypes.c_int64(real_media),
             ctypes.c_int(1), ctypes.byref(why))
    check("explain a piece", rc == 0 and bool(why), str(rc))
    if rc == 0 and why:
        e = why.contents
        check("explain: title, score, history and weights",
              e.title and e.finished == 1 and 1 <= e.stars <= 5 and e.score_w > 0 and e.avg_w > 0
              and 0.5 <= e.ctx <= 2 and e.recordings >= 1 and e.last > 0 and not e.never
              and 0.66 <= e.momentum <= 1.51 and e.momentum_events >= 0,
              str((e.title, e.finished, e.stars, e.score_w, e.avg_w, e.ctx, e.last, e.never)))
        core.vlc_ml_radio_explanation_release(why)
why2 = ctypes.POINTER(Explanation)()
check("explain an unknown piece fails",
      ctl("VLC_ML_RADIO_EXPLAIN", ctypes.c_int64(0), ctypes.c_int64(99999), ctypes.c_int(1), ctypes.byref(why2)) != 0)

# --- export
out = os.path.join(prof, "history.csv")
check("export the history", ctl("VLC_ML_EXPORT_PLAY_HISTORY", out.encode()) == 0)
raw = open(out, "rb").read() if os.path.exists(out) else b""
lines = raw.decode("utf-8-sig", "replace").split("\r\n") if raw else []
check("export: byte order mark, header and one line per event",
      raw.startswith(b"\xef\xbb\xbf") and len(lines) == n_events + 2 and lines[0].startswith("time_utc,unix_time,")
      and lines[-1] == "", str(lines))
check("export: the skip carries action, station, device",
      any(",skipped,0.400," in l and ",desktop" not in l and ",web_app," in l for l in lines), str(lines))
check("export: the mood is named", any(",wistful," in l for l in lines), str(lines))
check("export: no leftover partial file", not os.path.exists(out + ".part"))
check("export to an impossible place fails cleanly",
      ctl("VLC_ML_EXPORT_PLAY_HISTORY", os.path.join(prof, "no", "such", "dir", "h.csv").encode()) != 0)

# --- import: the same file again adds nothing; a changed one adds the new line
class ImportResult(ctypes.Structure):
    _fields_ = [("added", ctypes.c_uint), ("dups", ctypes.c_uint),
                ("rejected", ctypes.c_uint), ("linked", ctypes.c_uint)]
res = ImportResult()
check("import the same file: nothing new",
      ctl("VLC_ML_IMPORT_PLAY_HISTORY", out.encode(), ctypes.byref(res)) == 0
      and (res.added, res.dups, res.rejected) == (0, n_events, 0), str((res.added, res.dups, res.rejected)))
extra = os.path.join(prof, "more.csv")
with open(extra, "wb") as fh:
    fh.write(b"\xef\xbb\xbfunix_time,action,fraction_heard,work_title,composer,device\r\n"
             b"1700000000,finished,1.000,\"Sonata, \"\"Moonlight\"\"\",Beethoven,desktop\r\n"
             b"1700000100,bogus,1.000,x,y,desktop\r\n"
             b"notatime,finished,1.000,x,y,desktop\r\n")
check("import a file with a new line, a bad action and a bad time",
      ctl("VLC_ML_IMPORT_PLAY_HISTORY", extra.encode(), ctypes.byref(res)) == 0
      and (res.added, res.dups, res.rejected) == (1, 0, 2), str((res.added, res.dups, res.rejected)))
check("import: not a history file refused",
      ctl("VLC_ML_IMPORT_PLAY_HISTORY", os.path.join(prof, "nothing.csv").encode(), ctypes.byref(res)) != 0)
open(os.path.join(prof, "junk.csv"), "w").write("hello\nworld\n")
check("import: a file without the history columns refused",
      ctl("VLC_ML_IMPORT_PLAY_HISTORY", os.path.join(prof, "junk.csv").encode(), ctypes.byref(res)) != 0)
out2 = os.path.join(prof, "history2.csv")
ctl("VLC_ML_EXPORT_PLAY_HISTORY", out2.encode())
check("the imported title with a comma and quotes survives an export",
      'Sonata, ""Moonlight""' in open(out2, encoding="utf-8-sig").read())

check("delete station", ctl("VLC_ML_STATION_DELETE", ctypes.c_int64(sid.value)) == 0)
ev = events("VLC_ML_PLAY_EVENTS_OF_MEDIA", mid)
check("history survives station removal", ev is not None and len(ev) == 2 and ev[0][2] == 0, str(ev))

lib.libvlc_release.argtypes = [ctypes.c_void_p]
lib.libvlc_release(inst)
print("\n%d failed" % len(fails) if fails else "\nall passed")
sys.exit(1 if fails else 0)
