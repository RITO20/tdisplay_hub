# PlatformIO pre-build step: puts config.ini into a header in the build folder (.pio, ignored by git).
import configparser, os, sys
Import("env")
root = env.subst("$PROJECT_DIR")
cfg = configparser.ConfigParser(interpolation=None)
if not cfg.read(os.path.join(root, "config.ini"), encoding="utf-8"):
    sys.exit("config.ini is missing. Copy config.example.ini to config.ini and fill it in.")
def val(s, k, default=""):
    v = cfg.get(s, k, fallback="").strip() or default
    if not v and k != "password":
        sys.exit(f"config.ini: [{s}] {k} is empty")
    return v
def c(s):  # any bytes -> safe C string
    return '"' + "".join(f"\\{b:03o}" for b in s.encode()) + '"'
port = int(val("octoprint", "port", "80"))
text = "\n".join(["#pragma once",
    f"#define CFG_SSID {c(val('wifi', 'ssid'))}", f"#define CFG_PASS {c(val('wifi', 'password'))}",
    f"#define CFG_HOST {c(val('octoprint', 'host'))}", f"#define CFG_PORT {port}",
    f"#define CFG_KEY {c(val('octoprint', 'api_key'))}",
    f"#define CFG_TZ {c(val('clock', 'tz', 'IST-5:30'))}", ""])
out = os.path.join(env.subst("$BUILD_DIR"), "config")
os.makedirs(out, exist_ok=True)
path = os.path.join(out, "config_gen.h")
if not os.path.exists(path) or open(path).read() != text:
    with open(os.open(path, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600), "w") as f: f.write(text)
env.Append(CPPPATH=[out])
