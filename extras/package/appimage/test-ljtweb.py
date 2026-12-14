#!/usr/bin/env python3
"""Tests the LJT-Classical web server's password handling with the real module.

  test-ljtweb.py <extracted AppDir> [web app dir]

Checks that a typed password is turned into a salted hash and removed from the
settings, that the hash survives a restart and a new process, that wrong
passwords are refused and an address that keeps guessing is locked out, that
damaged settings cannot hang the server, and that the security headers and the
Secure cookie flag are sent. Extract the AppImage first
(LJT-Classical-x86_64.AppImage --appimage-extract) and pass squashfs-root.
Needs Linux (it connects from 127.0.0.2..4 to test the per-address lockout).
"""
import ctypes, os, sys, time, json, base64, http.client, threading

import tempfile, shutil
app = os.path.abspath(sys.argv[1])
webroot = sys.argv[2] if len(sys.argv) > 2 and sys.argv[2] != "stage2" else f"{app}/usr/share/vlc/ljtweb"
stage2 = sys.argv[-1] == "stage2"
cfg = os.environ.get("LJTWEB_TEST_CFG") or tempfile.mkdtemp(prefix="ljtweb-test-")
os.environ["LJTWEB_TEST_CFG"] = cfg
os.makedirs(cfg, exist_ok=True)
os.environ["XDG_CONFIG_HOME"] = cfg
os.environ["HOME"] = cfg
os.environ["LD_LIBRARY_PATH"] = f"{app}/usr/lib"
os.environ["VLC_PLUGIN_PATH"] = f"{app}/usr/lib/vlc/plugins"
os.environ["VLC_DATA_PATH"] = f"{app}/usr/share/vlc"
core = ctypes.CDLL(f"{app}/usr/lib/libvlccore.so.9", mode=ctypes.RTLD_GLOBAL)
lib = ctypes.CDLL(f"{app}/usr/lib/libvlc.so.12")
lib.libvlc_new.restype = ctypes.c_void_p
VLC_VAR_STRING = 0x0040
class Val(ctypes.Union):
    _fields_ = [("psz", ctypes.c_char_p), ("i", ctypes.c_int64)]
core.var_Type.argtypes = [ctypes.c_void_p, ctypes.c_char_p]
core.var_SetChecked.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int, Val]
core.var_GetChecked.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int, ctypes.POINTER(Val)]
core.config_PutPsz.argtypes = [ctypes.c_char_p, ctypes.c_char_p]
core.config_PutInt.argtypes = [ctypes.c_char_p, ctypes.c_int64]
core.config_GetPsz.argtypes = [ctypes.c_char_p]
core.config_GetPsz.restype = ctypes.c_char_p
core.intf_Create.argtypes = [ctypes.c_void_p, ctypes.c_char_p]
fails = 0
def check(name, cond, extra=""):
    global fails
    print(("PASS " if cond else "FAIL ") + name + (f"  [{extra}]" if extra and not cond else ""))
    if not cond: fails += 1

def start_vlc():
    args = [b"vlc", b"--no-ignore-config", b"--no-media-library", b"--no-video", b"--no-audio", b"-I", b"none"]
    argv = (ctypes.c_char_p * len(args))(*args)
    inst = lib.libvlc_new(len(args), argv)
    assert inst
    return inst, ctypes.c_void_p.from_address(inst).value

def status(libvlc):
    if core.var_Type(libvlc, b"ljtweb-status") == 0: return ""
    v = Val(); core.var_GetChecked(libvlc, b"ljtweb-status", VLC_VAR_STRING, ctypes.byref(v))
    return v.psz.decode() if v.psz else ""

def req(port, path="/api/ping", pw=None, headers=None, src=None, method="GET", cookie=None):
    c = http.client.HTTPConnection("127.0.0.1", port, timeout=10, source_address=(src, 0) if src else None)
    h = dict(headers or {})
    if pw is not None: h["Authorization"] = "Basic " + base64.b64encode(f"x:{pw}".encode()).decode()
    if cookie: h["Cookie"] = cookie
    c.request(method, path, headers=h)
    r = c.getresponse(); body = r.read()
    out = (r.status, {k.lower(): v for k, v in r.getheaders()}, body)
    c.close(); return out

PORT = 8113
PW = "correct horse battery staple"
conf = os.path.join(cfg, "ljt-classical", "vlcrc")

if not stage2:
    # ---------- first run: a plain password is converted ----------
    inst, libvlc = start_vlc()
    core.config_PutPsz(b"ljtweb-host", b"127.0.0.1"); core.config_PutInt(b"ljtweb-port", PORT)
    core.config_PutPsz(b"ljtweb-root", webroot.encode())
    core.config_PutPsz(b"ljtweb-password-hash", b"")
    core.config_PutPsz(b"ljtweb-password", PW.encode())
    t = time.time(); rc = core.intf_Create(libvlc, b"ljtweb")
    print(f"start took {time.time()-t:.2f}s (includes hashing)")
    check("server starts with a plain password", rc == 0 and status(libvlc).startswith("running"), status(libvlc))
    h = core.config_GetPsz(b"ljtweb-password-hash"); h = h.decode() if h else ""
    p = core.config_GetPsz(b"ljtweb-password"); p = p.decode() if p else ""
    check("hash stored in the right format", h.startswith("pbkdf2-sha512$210000$") and len(h.split("$")) == 4, h)
    check("plain password removed from the settings", p == "", p)
    txt = open(conf).read() if os.path.exists(conf) else ""
    check("vlcrc was written and does not contain the password", os.path.exists(conf) and PW not in txt)
    check("vlcrc contains the hash", h and h in txt)

    # ---------- authentication ----------
    s, hd, _ = req(PORT, "/api/ping");                      check("no credentials -> 401", s == 401, s)
    t = time.time(); s, hd, _ = req(PORT, "/api/ping", pw="wrong"); dt = time.time() - t
    check("wrong password -> 401", s == 401, s)
    t = time.time(); s, hd, b = req(PORT, "/api/ping", pw=PW); dt = time.time() - t
    check("right password -> 200", s == 200, s)
    print(f"one password check took {dt*1000:.0f} ms")
    check("a check is not instant but not slow either (20 ms .. 2 s)", 0.02 < dt < 2.0, dt)
    s, hd, b = req(PORT, "/api/login", pw=PW)
    check("login -> 200 + cookie", s == 200 and "ljtsid=" in hd.get("set-cookie", ""), hd.get("set-cookie"))
    sc = hd.get("set-cookie", "")
    check("cookie HttpOnly, SameSite=Strict, not Secure over plain http", "HttpOnly" in sc and "SameSite=Strict" in sc and "Secure" not in sc, sc)
    cookie = sc.split(";")[0]
    s, _, _ = req(PORT, "/api/ping", cookie=cookie);        check("cookie session works", s == 200, s)
    s, hd, _ = req(PORT, "/api/login", pw=PW, headers={"X-Forwarded-Proto": "https"})
    check("behind an https proxy the cookie is Secure", "Secure" in hd.get("set-cookie", ""), hd.get("set-cookie"))

    # ---------- security headers ----------
    s, hd, b = req(PORT, "/")
    check("app page served", s == 200 and b"<html" in b.lower(), s)
    for k in ["content-security-policy", "x-frame-options", "referrer-policy", "cross-origin-resource-policy", "permissions-policy", "x-content-type-options"]:
        check(f"header {k} on the page", k in hd, hd.keys())
    s, hd, _ = req(PORT, "/api/ping", pw=PW)
    check("security headers also on API responses", "content-security-policy" in hd and hd.get("x-frame-options") == "DENY")
    s, hd, _ = req(PORT, "/api/nope")
    check("and on errors", "content-security-policy" in hd, s)

    # ---------- throttling ----------
    codes = [req(PORT, "/api/ping", pw="bad%d" % i, src="127.0.0.2")[0] for i in range(10)]
    print("codes from 127.0.0.2:", codes)
    check("first 8 wrong passwords are 401", codes[:8] == [401]*8, codes)
    check("then the address is locked out (429)", codes[8:] == [429, 429], codes)
    s, hd, _ = req(PORT, "/api/ping", pw=PW, src="127.0.0.2")
    check("even the right password is refused during the lockout", s == 429 and hd.get("retry-after") == "300", (s, hd.get("retry-after")))
    s, _, _ = req(PORT, "/api/ping", pw=PW, src="127.0.0.1")
    check("another address is not affected", s == 200, s)
    t = time.time(); req(PORT, "/api/ping", pw="x", src="127.0.0.2"); dt = time.time() - t
    check("a locked-out request costs no password check", dt < 0.02, dt)
    s, _, _ = req(PORT, "/api/ping", cookie=cookie, src="127.0.0.2")
    check("a valid session cookie still works from a locked-out address", s == 200, s)

    # ---------- restart in the same process ----------
    core.var_SetChecked(libvlc, b"ljtweb-control", VLC_VAR_STRING, Val(psz=b"start")); time.sleep(0.5)
    s, _, _ = req(PORT, "/api/ping", pw=PW);               check("after a restart the same password works", s == 200, s)
    core.var_SetChecked(libvlc, b"ljtweb-control", VLC_VAR_STRING, Val(psz=b"stop")); time.sleep(0.3)
    lib.libvlc_release.argtypes = [ctypes.c_void_p]; lib.libvlc_release(inst)

    import subprocess
    r = subprocess.run([sys.executable, "-I", __file__, app, webroot, "stage2"], env=os.environ); fails += r.returncode
    shutil.rmtree(cfg, ignore_errors=True)
    print("\nFAILED:", fails); sys.exit(1 if fails else 0)

# ---------- second process: reads the hash from the saved file ----------
inst, libvlc = start_vlc()
core.config_PutInt(b"ljtweb-port", PORT + 1); core.config_PutPsz(b"ljtweb-root", webroot.encode())
core.config_PutPsz(b"ljtweb-host", b"127.0.0.1")
check("second process sees the stored hash", (core.config_GetPsz(b"ljtweb-password-hash") or b"").startswith(b"pbkdf2-sha512$"))
h = (core.config_GetPsz(b"ljtweb-password-hash") or b"").decode()
rc = core.intf_Create(libvlc, b"ljtweb")
check("second process starts from the hash alone", rc == 0 and status(libvlc).startswith("running"), status(libvlc))
s, _, _ = req(PORT + 1, "/api/ping", pw=PW);           check("password works in the second process", s == 200, s)
s, _, _ = req(PORT + 1, "/api/ping", pw=PW + "x");     check("a different password does not", s == 401, s)

# ---------- changing the password ----------
core.config_PutPsz(b"ljtweb-password", b"new password")
core.var_SetChecked(libvlc, b"ljtweb-control", VLC_VAR_STRING, Val(psz=b"start")); time.sleep(0.6)
s1, _, _ = req(PORT + 1, "/api/ping", pw="new password"); s2, _, _ = req(PORT + 1, "/api/ping", pw=PW, src="127.0.0.3")
check("new password accepted, old one refused", s1 == 200 and s2 == 401, (s1, s2))
h2 = core.config_GetPsz(b"ljtweb-password-hash").decode()
check("a new salt was used", h2 != h and h2.split("$")[2] != h.split("$")[2])

# ---------- damaged settings ----------
for bad in ["pbkdf2-sha512$99999999999$aa$bb", "pbkdf2-sha512$210000$zz$yy", "garbage", "pbkdf2-sha512$210000$" + "00"*16 + "$" + "00"*63]:
    core.config_PutPsz(b"ljtweb-password-hash", bad.encode()); core.config_PutPsz(b"ljtweb-password", b"")
    core.var_SetChecked(libvlc, b"ljtweb-control", VLC_VAR_STRING, Val(psz=b"start")); time.sleep(0.4)
    t = time.time(); s, _, _ = req(PORT + 1, "/api/ping", pw="new password", src="127.0.0.4"); dt = time.time() - t
    check(f"damaged hash {bad[:28]!r}: refused quickly", s in (401, 429) and dt < 3, (s, dt))
lib.libvlc_release(inst)
print("\nFAILED:", fails)
sys.exit(1 if fails else 0)
