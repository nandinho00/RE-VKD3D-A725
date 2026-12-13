import json
import shutil
from pathlib import Path
root = Path("package")
files = []
for arch, folder in [(64, "system32"), (32, "syswow64")]:
    dst = root / folder
    dst.mkdir(parents=True, exist_ok=True)
    for dll in ("d3d12.dll", "d3d12core.dll"):
        matches = list(Path(f"upstream/build-{arch}").rglob(dll))
        if len(matches) != 1:
            raise SystemExit(f"Expected one {dll}: {matches}")
        shutil.copy2(matches[0], dst / dll)
        files.append({"source": f"{folder}/{dll}", "target": "$" + "{" + folder + "}/" + dll})
(root / "profile.json").write_text(json.dumps({"type":"VKD3D","versionName":"RE9-A725-UMAX02.1","versionCode":10403,"description":"RE9 UMAX02.1 compute visibility replay on GS01.1 + NX02v1","files":files}, indent=2))
