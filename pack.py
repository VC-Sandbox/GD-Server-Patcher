#!/usr/bin/env python3
"""pack.py out.geode mod.json mod.dll - a .geode file is a zip with mod.json and <id>.dll"""
import json, sys, zipfile
out, info, dll = sys.argv[1:]
with open(info) as f: name = json.load(f)['id']
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
    z.write(info, 'mod.json'); z.write(dll, name + '.dll')
