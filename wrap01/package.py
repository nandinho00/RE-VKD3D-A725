#!/usr/bin/env python3
"""Build or independently verify a Ludashi WCP. Run from the repository root."""
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess as sp
import sys
import tempfile

WCP = Path("artifacts/RE9-VKD3D-WRAP01.wcp")
ROOT = Path("wrap01")
TARGETS = {"system32": (64, "x86_64", 0x8664), "syswow64": (32, "i686", 0x14c)}
DLLS = {"d3d12.dll": ("D3D12CreateDevice", "D3D12GetInterface"),
        "d3d12core.dll": ("D3D12GetInterface", "D3D12SDKVersion")}
PROFILE = {
    "type": "VKD3D", "versionName": "RE9-A725-WRAP01", "versionCode": 10701,
    "description": "RE9 / FD725: WRAP01 opt-in strict meshlet byte addresses on CULL02 local8 + UMAX02.1.",
    "files": [{"source": f"{folder}/{dll}", "target": f"${{{folder}}}/{dll}"}
              for folder in TARGETS for dll in DLLS]
}

def run(*args):
    return sp.check_output(args)

def check(test, why):
    if not test:
        raise SystemExit(str(why))

def sha(src):
    return hashlib.sha256(src).hexdigest()

def check_dll(path):
    folder = path.parent.name
    _, prefix, machine = TARGETS[folder]
    contents = path.read_bytes()
    check(contents[:2] == b'MZ', path)
    offset = struct.unpack_from('<I', contents, 60)[0]
    check(contents[offset:offset+4] == b'PE\0\0' and
          struct.unpack_from('<H', contents, offset+4)[0] == machine and
          struct.unpack_from('<H', contents, offset+22)[0] & 0x2000, path)
    pe = run(f"{prefix}-w64-mingw32-objdump", "-p", str(path)).decode(errors="replace")
    for symbol in DLLS[path.name]:
        check(re.search(r'\b'+symbol+r'\b', pe), f"{path}: missing {symbol}")
    deps = {dll.lower() for dll in re.findall(r'DLL Name: (\S+)', pe)}
    check(deps and not any(d.startswith(('libstdc++', 'libgcc', 'libwinpthread')) for d in deps),
          f"unexpected runtime DLL dependency: {deps}")
    check(b"CULL_ROUTE_MODE" not in contents and b"ROUTE_VK " not in contents and
          b"ROUTE_TEST" not in contents, "test-only code in DLL")
    if path.name == "d3d12.dll":
        check(b"WRAP01 wrapper build=10701" in contents, f"{path}: wrong frontend revision")
    if path.name == "d3d12core.dll":
        for tag in (b"WRAP01 core build=10701", b"WRAP01 strict_meshlet=", b"WRAP01 meshlet=",
                    b"VKD3D_RE9_STRICT_MESHLET", b"RE9-WRAP01-strict-meshlet-v1", b".wrap01-meshlet-v1-",
                    b"CULL02 config batch_env=",
                    b"guard8",
                    b"CULL02 enabled workers=", b"CULL01.1 rejected ExecuteIndirect", b"local8",
                    b"CULL02 b677d48c0873c782 local_owner=", b".cull02-local-v1-", b"RE9-CULL02-local-owner-v1",
                    b".cull011-v2-", b"VKD3D_RE9_CULL01_BATCH", b"CULL01 recorded hash=b677d48c0873c782",
                    b"CULL01 retired submission", b"UMAX02.1 recorded=", b"GS01.1 device=", b"NX02v1 submit="):
            check(tag in contents, f"missing {tag!r}: {path}")
    return sha(contents)

def build():
    if WCP.exists():
        raise SystemExit(f"Refusing to overwrite {WCP}. Use a clean output directory or --verify.")
    with tempfile.TemporaryDirectory() as tmp:
        catalog = Path(tmp)
        (catalog/"profile.json").write_text(json.dumps(PROFILE, indent=2)+"\n")
        for folder, (bits, prefix, _) in TARGETS.items():
            (catalog/folder).mkdir()
            for name in DLLS:
                source = Path(f"upstream/build-{bits}/libs/{name[:-4]}/{name}")
                dest = catalog/folder/name
                sp.run([f"{prefix}-w64-mingw32-strip", "--strip-all", "-o", dest, source], check=True)
                check_dll(dest)
        archive = run("tar", "--sort=name", "--mtime=@0", "--owner=0", "--group=0", "--numeric-owner",
                      "--mode=u+rwX,go+rX,go-w", "-C", tmp, "-cf", "-", "profile.json", *TARGETS)
        compressed = sp.run(["zstd", "-q", "-19", "-c"], input=archive, capture_output=True, check=True).stdout
        with WCP.open("xb") as out:
            out.write(compressed)

def verify():
    sp.run(["zstd", "-qt", WCP], check=True)
    listing = run("tar", "--zstd", "-tf", WCP).decode().splitlines()
    expected = ["profile.json", "system32/", "syswow64/"]+[f["source"] for f in PROFILE["files"]]
    check(sorted(listing) == sorted(expected), f"unexpected WCP contents: {listing!r}")
    check(json.loads(run("tar", "--zstd", "-xOf", WCP, "profile.json")) == PROFILE, "incorrect WCP profile")
    hashes = []
    with tempfile.TemporaryDirectory() as tmp:
        for entry in PROFILE["files"]:
            name = entry["source"]
            path = Path(tmp) / name
            path.parent.mkdir(exist_ok=True)
            path.write_bytes(run("tar", "--zstd", "-xOf", WCP, name))
            hashes.append(f"{check_dll(path)}  {name}\n")
    return "".join(hashes)

if __name__=="__main__":
    verify_only = sys.argv[1:] == ["--verify"]
    manifest_dir = ROOT
    if len(sys.argv)==3 and sys.argv[1]=="--out":
        manifest_dir = Path(sys.argv[2])
        manifest_dir.mkdir(parents=True, exist_ok=False)
        WCP = manifest_dir / WCP.name
    elif not verify_only:
        raise SystemExit("usage: python3 wrap01/package.py --verify | --out NEW_DIRECTORY")
    if not verify_only:
        build()
    hashes = verify()
    paths = [WCP, ROOT/"WRAP01.patch", ROOT/"full-from-91320c71.patch"]
    totals = "".join(f"{sha(p.read_bytes())}  {p}\n" for p in paths)
    for file, text in [("DLL.sha256", hashes), ("SHA256SUMS", totals)]:
        if verify_only:
            check((ROOT/file).read_text() == text, "mismatch: "+file)
        else:
            (manifest_dir/file).write_text(text)
    print(totals + hashes, end="")
