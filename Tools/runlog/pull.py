#!/usr/bin/env python3
"""Pull FrontRooms runs (run log v2) from the line's Cloudflare Worker into a folder outside the repo, and list them.

Usage:
  python3 pull.py [--endpoint URL] [--out DIR]     download the runs not yet here, then print the table
  python3 pull.py --table [--out DIR]              only print the table of the runs already here
  python3 pull.py --unpack FILE --dest DIR         unpack one container file (a raw /v1/get download)

The read key (the Worker's READ_KEY) comes from the environment variable FR_RUNLOG_KEY or from the file
~/.frontrooms_runlog_key (one line, chmod 600). It is Red's and never goes into the repo.
The endpoint comes from --endpoint or from the game's Assets/Scripts/RunLog/Resources/FrontRoomsRunLogConfig.txt.
Default output: ~/FrontRoomsPlaytest/testflight/<yyyymmdd>/<install8>/<run>/ (the repo is public: never inside it).
Runs copied by hand from a device (Files or Finder: the app's runs/ folder) can be listed with --table --out <that folder>.
Python 3 standard library only.
"""
import argparse
import gzip
import json
import os
import sys
import urllib.parse
import urllib.request

ALLOWED = {"run.json", "survey.json", "events.csv", "trace.csv", "v1_events.csv"}
HERE = os.path.dirname(os.path.abspath(__file__))
CONFIG = os.path.join(HERE, "..", "..", "Assets", "Scripts", "RunLog", "Resources", "FrontRoomsRunLogConfig.txt")
DEFAULT_OUT = os.path.expanduser("~/FrontRoomsPlaytest/testflight")
AGENT = "frontrooms-runlog-pull/2"


def read_key():
    key = os.environ.get("FR_RUNLOG_KEY", "").strip()
    if not key:
        path = os.path.expanduser("~/.frontrooms_runlog_key")
        if os.path.exists(path):
            with open(path, encoding="utf-8") as f:
                key = f.read().strip()
    if len(key) < 16:
        sys.exit("No read key: set FR_RUNLOG_KEY or write it to ~/.frontrooms_runlog_key (16 characters or more).")
    return key


def endpoint_from_config():
    try:
        with open(CONFIG, encoding="utf-8") as f:
            for line in f:
                line = line.strip()
                if line.startswith("endpoint="):
                    return line.split("=", 1)[1].strip()
    except OSError:
        pass
    return ""


def request(url, key):
    req = urllib.request.Request(url, headers={"Authorization": "Bearer " + key, "User-Agent": AGENT})
    with urllib.request.urlopen(req, timeout=60) as r:
        return r.read(), dict(r.headers)


def unpack(data, dest):
    """FRRUN1 container: per file, 'name TAB length LF', the bytes, LF. Only known names are written."""
    head = b"FRRUN1\n"
    if not data.startswith(head):
        raise ValueError("not a run container")
    os.makedirs(dest, exist_ok=True)
    i = len(head)
    written = []
    while i < len(data):
        nl = data.index(b"\n", i)
        name, length = data[i:nl].decode("ascii").split("\t")
        length = int(length)
        start = nl + 1
        end = start + length
        if end > len(data):
            raise ValueError("truncated container")
        safe = os.path.basename(name)
        if safe in ALLOWED:
            with open(os.path.join(dest, safe), "wb") as f:
                f.write(data[start:end])
            written.append(safe)
        i = end + 1
    return written


def pull(base, out, key):
    base = base.rstrip("/")
    cursor = None
    got = 0
    while True:
        url = base + "/v1/list" + ("?cursor=" + urllib.parse.quote(cursor) if cursor else "")
        body, _ = request(url, key)
        page = json.loads(body)
        for k in page.get("keys", []):
            name = k["name"]  # run/<yyyymmdd>/<install8>/<run>
            parts = name.split("/")
            if len(parts) != 4:
                continue
            dest = os.path.join(out, parts[1], parts[2], parts[3])
            if os.path.exists(os.path.join(dest, "run.json")):
                continue
            data, headers = request(base + "/v1/get?key=" + urllib.parse.quote(name), key)
            if (k.get("metadata") or {}).get("enc") == "gzip" or headers.get("X-FR-Enc") == "gzip":
                data = gzip.decompress(data)
            unpack(data, dest)
            with open(os.path.join(dest, "server.json"), "w", encoding="utf-8") as f:
                json.dump({"key": name, "metadata": k.get("metadata") or {}}, f, indent=1)
            got += 1
        cursor = page.get("cursor")
        if not cursor:
            break
    print("downloaded %d new run(s) into %s" % (got, out))


def runs_under(root):
    for dirpath, _dirs, files in os.walk(root):
        if "run.json" in files:
            yield dirpath


def table(out):
    rows = []
    for d in runs_under(out):
        try:
            with open(os.path.join(d, "run.json"), encoding="utf-8") as f:
                r = json.load(f)
        except (OSError, ValueError):
            continue
        s = {}
        sp = os.path.join(d, "survey.json")
        if os.path.exists(sp):
            try:
                with open(sp, encoding="utf-8") as f:
                    s = json.load(f)
            except (OSError, ValueError):
                s = {}
        legs = r.get("legs") or []
        lost_max = max([l.get("lost_max", 0) or 0 for l in legs] or [0])
        b = r.get("build") or {}
        rows.append([
            (r.get("start_local") or "")[:16],
            (r.get("install_id") or "")[:8],
            r.get("device", ""),
            "%s (%s)" % (b.get("version", ""), b.get("number", "")),
            r.get("outcome", ""),
            str(r.get("floor_max", "")),
            "%.1f" % ((r.get("game_s") or 0) / 60.0),
            str(len(legs)),
            str(lost_max),
            "skip" if s.get("skipped") else str(s.get("lost", "")),
            "" if s.get("skipped") else str(s.get("scared", "")),
            ",".join(s.get("warned_by") or []) if not s.get("skipped") else "",
        ])
    rows.sort()
    head = ["start", "install", "device", "build", "outcome", "floor", "min", "legs", "lost", "felt lost", "scared", "warned by"]
    widths = [max(len(head[i]), *(len(r[i]) for r in rows)) if rows else len(head[i]) for i in range(len(head))]
    print("  ".join(h.ljust(w) for h, w in zip(head, widths)))
    for r in rows:
        print("  ".join(c.ljust(w) for c, w in zip(r, widths)))
    print("%d run(s)" % len(rows))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--endpoint", default="")
    ap.add_argument("--out", default=DEFAULT_OUT)
    ap.add_argument("--table", action="store_true")
    ap.add_argument("--unpack", default="")
    ap.add_argument("--dest", default="")
    a = ap.parse_args()
    out = os.path.expanduser(a.out)
    if a.unpack:
        with open(a.unpack, "rb") as f:
            data = f.read()
        if data[:2] == b"\x1f\x8b":
            data = gzip.decompress(data)
        print(unpack(data, os.path.expanduser(a.dest or ".")))
        return
    if not a.table:
        base = a.endpoint or endpoint_from_config()
        if not base:
            sys.exit("No endpoint: pass --endpoint or set endpoint= in FrontRoomsRunLogConfig.txt.")
        pull(base, out, read_key())
    table(out)


if __name__ == "__main__":
    main()
