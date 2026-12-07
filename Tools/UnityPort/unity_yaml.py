"""Minimal Unity YAML scene parser + guid map. Used by the port tools."""
import os, re, json, sys

UNITY_ROOT = r"C:\Users\fabio\Documents\Unity\tamischesummfetznALL-master\tamischesummfetznALL-master"
ASSETS = os.path.join(UNITY_ROOT, "Assets")

def build_guid_map():
    m = {}
    for root, dirs, files in os.walk(ASSETS):
        for f in files:
            if f.endswith(".meta"):
                p = os.path.join(root, f)
                try:
                    with open(p, encoding="utf-8", errors="ignore") as fh:
                        for line in fh:
                            if line.startswith("guid:"):
                                m[line.split(":",1)[1].strip()] = os.path.relpath(p[:-5], ASSETS)
                                break
                except Exception:
                    pass
    return m

HDR = re.compile(r"^--- !u!(\d+) &(-?\d+)( stripped)?")

def parse_docs(path):
    """Return dict fileID -> (classID, typeName, text, stripped)"""
    docs = {}
    cur = None
    buf = []
    with open(path, encoding="utf-8", errors="ignore") as fh:
        for line in fh:
            m = HDR.match(line)
            if m:
                if cur: docs[cur[1]] = (cur[0], buf[0].strip().rstrip(":") if buf else "", "".join(buf), cur[2])
                cur = (int(m.group(1)), m.group(2), bool(m.group(3)))
                buf = []
            elif cur:
                buf.append(line)
    if cur: docs[cur[1]] = (cur[0], buf[0].strip().rstrip(":") if buf else "", "".join(buf), cur[2])
    return docs
