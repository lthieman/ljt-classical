"""Tests the web server's radio endpoints (why, rate, event, next) with the real modules.
Usage: test-ljtweb-radio.py <extracted AppDir> <vlc_media_library.h>"""
import ctypes, os, sys, time, json, base64, http.client, tempfile, wave
app = os.path.abspath(sys.argv[1])
prof = tempfile.mkdtemp(prefix="ljt-webradio-")
for k in ("HOME", "XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_CACHE_HOME"):
    os.environ[k] = prof
os.environ["LD_LIBRARY_PATH"] = f"{app}/usr/lib"
os.environ["VLC_PLUGIN_PATH"] = f"{app}/usr/lib/vlc/plugins"
os.environ["VLC_DATA_PATH"] = f"{app}/usr/share/vlc"
core = ctypes.CDLL(f"{app}/usr/lib/libvlccore.so.9", mode=ctypes.RTLD_GLOBAL)
lib = ctypes.CDLL(f"{app}/usr/lib/libvlc.so.12")
lib.libvlc_new.restype = ctypes.c_void_p
core.config_PutPsz.argtypes = [ctypes.c_char_p, ctypes.c_char_p]
core.config_PutInt.argtypes = [ctypes.c_char_p, ctypes.c_int64]
core.intf_Create.argtypes = [ctypes.c_void_p, ctypes.c_char_p]
args = [b"vlc", b"--media-library", b"--no-video", b"--no-audio", b"-I", b"none"]
argv = (ctypes.c_char_p * len(args))(*args)
inst = lib.libvlc_new(len(args), argv)
libvlc = ctypes.c_void_p.from_address(inst).value
core.vlc_ml_instance_get.restype = ctypes.c_void_p
core.vlc_ml_instance_get.argtypes = [ctypes.c_void_p]
ml = core.vlc_ml_instance_get(libvlc)
PORT, PW = 8123, "pw-for-test"
core.config_PutPsz(b"ljtweb-host", b"127.0.0.1"); core.config_PutInt(b"ljtweb-port", PORT)
core.config_PutPsz(b"ljtweb-root", f"{app}/usr/share/vlc/ljtweb".encode())
core.config_PutPsz(b"ljtweb-password", PW.encode())
assert core.intf_Create(libvlc, b"ljtweb") == 0
music = os.path.join(prof, "music"); os.makedirs(music)
with wave.open(os.path.join(music, "Sonata.wav"), "wb") as wf:
    wf.setnchannels(1); wf.setsampwidth(2); wf.setframerate(8000); wf.writeframes(b"\0\0" * 16000)
core.vlc_ml_control.restype = ctypes.c_int
auth = "Basic " + base64.b64encode(f"x:{PW}".encode()).decode()
def req(path, method="GET"):
    c = http.client.HTTPConnection("127.0.0.1", PORT, timeout=10)
    c.request(method, path, headers={"Authorization": auth, "X-Requested-With": "ljt"})
    r = c.getresponse(); b = r.read(); c.close(); return r.status, b
fails = []
def check(n, ok, x=""):
    print(("PASS " if ok else "FAIL ") + n + (f" [{x}]" if x and not ok else "")); 
    if not ok: fails.append(n)
# add the folder through the same control the app uses (VLC_ML_ADD_FOLDER)
import re
hdr = open(sys.argv[2]).read()
body = hdr[hdr.index("enum vlc_ml_control"):]
body = re.sub(r"/\*.*?\*/", "", body[:body.index("\n};")], flags=re.S)
C = {n: i for i, n in enumerate(re.findall(r"^\s*(VLC_ML_[A-Z_0-9]+)\s*,", body, flags=re.M))}
req("/api/radio/stations")  # starts the library
core.vlc_ml_control(ctypes.c_void_p(ml), C["VLC_ML_ADD_FOLDER"], ("file://" + music).encode())
pick = None
for _ in range(120):
    time.sleep(0.5)
    s, b = req("/api/radio/next?station=0&work=0&media=0")
    d = json.loads(b) if s == 200 else {}
    if d.get("tracks"): pick = d; break
if pick is None and os.environ.get("CI"):
    # no /dev/disk/by-uuid or usable mounts on this runner: the library can't scan a folder here
    print("skip the web API picks the scanned piece (this machine's mounts can't be scanned)")
else:
    check("the web API picks the scanned piece", pick is not None)
if pick:
    media, work = pick["tracks"][0]["id"], pick["work"]
    s, b = req(f"/api/radio/why?work={work}&media={media}")
    d = json.loads(b)
    check("why: found, with the numbers the page needs",
          s == 200 and d["found"] and d["title"] and 1000 <= d["stars"] <= 5000 and d["never"] is True
          and d["scoreWeight"] > 0 and d["averageWeight"] > 0 and isinstance(d["factors"], list)
          and isinstance(d["recent"], list) and 660 <= d["momentum"] <= 1510
          and d["momentumEvents"] >= 0, str(d))
    s, b = req(f"/api/radio/event?media={media}&work={work}&station=0&action=finished&percent=100", "POST")
    check("an event is recorded", s == 200, s)
    s, b = req(f"/api/radio/rate?media={media}&stars=5", "POST")
    check("rating is accepted", s == 200, (s, b))
    d = json.loads(req(f"/api/radio/why?work={work}&media={media}")[1])
    check("why: the rating and history show", d["rated"] == 5 and d["finished"] == 1 and d["never"] is False
          and d["stars"] == 5000 and d["last"] > 0 and any(e["action"] == 6 for e in d["recent"]), str(d))
    s, _ = req(f"/api/radio/rate?media={media}&stars=9", "POST"); check("rating 9 is refused", s == 400, s)
    s, _ = req(f"/api/radio/rate?media={media}", "POST"); check("rating without stars is refused", s == 400, s)
    s, _ = req(f"/api/radio/rate?media=0&stars=3", "POST"); check("rating without a media is refused", s == 400, s)
    s, _ = req(f"/api/radio/rate?media={media}&stars=3"); check("rating by GET is refused", s in (404, 405), s)
    s, b = req(f"/api/radio/rate?media={media}&stars=0", "POST")
    d = json.loads(req(f"/api/radio/why?work={work}&media={media}")[1])
    check("clearing the rating", s == 200 and d["rated"] == 0, str(d))
# the declared mood
s, b = req("/api/radio/mood"); d = json.loads(b) if s == 200 else {}
check("mood: none at first", s == 200 and d.get("mood") == 0 and d.get("left") == 0, b)
s, _ = req("/api/radio/mood?value=5", "POST"); check("mood: set", s == 200, s)
s, b = req("/api/radio/mood"); d = json.loads(b) if s == 200 else {}
check("mood: kept, lapses in about three hours", d.get("mood") == 5 and 10700 <= d.get("left", 0) <= 10800, b)
s, _ = req("/api/radio/mood?value=7", "POST"); check("mood: out of range is refused", s == 400, s)
s, _ = req("/api/radio/mood", "POST"); check("mood: no value is refused", s == 400, s)
s, b = req("/api/radio/mood"); check("mood: still the same after a refusal", json.loads(b).get("mood") == 5, b)
s, _ = req("/api/radio/mood?value=0", "POST"); check("mood: cleared", s == 200, s)
s, b = req("/api/radio/mood"); check("mood: none again", json.loads(b).get("mood") == 0, b)
s, b = req("/api/radio/why?work=0&media=999999"); check("why: unknown piece", s == 200 and json.loads(b) == {"found": False}, b)
s, b = req("/api/radio/why?work=abc"); check("why: bad id is refused", s == 400, s)
print("\nall passed" if not fails else f"\n{len(fails)} failed")
os._exit(1 if fails else 0)
