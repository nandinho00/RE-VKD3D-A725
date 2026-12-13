"""Offline UMAX01 inspection. Run with Python 3 and one capture directory."""
import hashlib
import struct
import sys
from pathlib import Path

names = ("Load Store Exchange CompareExchange CompareExchangeWeak IIncrement "
         "IDecrement IAdd ISub SMin UMin SMax UMax And Or Xor").split()
operations = dict(enumerate(names, 227))
operations.update({318: "FlagTestAndSet", 319: "FlagClear"})
targets = """2da56519650e5bc6 07e43d096e42a457 a6abd6924b9550dc 714a4b300eafeae8
0ba12036091e60e2 1cdc3417fdb87b17 86b7ac3c3ba8ff47 75815e8c51168802""".split()


def inspect(data):
    w = struct.unpack("<%dI" % (len(data) // 4), data)
    if len(w) < 5 or w[0] != 0x07230203:
        raise ValueError("invalid SPIR-V header")
    widths, constants, decorations = {}, {}, {}
    i = 5
    while i < len(w):
        n, op = w[i] >> 16, w[i] & 65535
        if not n or i + n > len(w):
            raise ValueError("invalid instruction at word %d" % i)
        a = w[i+1:i+n]
        if op == 21:
            widths[a[0]] = a[1]
        elif op == 43 and len(a) == 3:
            constants[a[1]] = a[2]
        elif op == 71 and a[1] in (33, 34):
            decorations.setdefault(a[0], {})[a[1]] = a[2]
        elif op in operations:
            store = op in (228, 319)
            p = 0 if store else 2
            scope = constants.get(a[p+1], "?")
            sem = [constants.get(x, "?") for x in a[p+2:p+(4 if op in (230, 231) else 3)]]
            print(" word", i, "OpAtomic"+operations[op], "result_bits",
                  "-" if store else widths.get(a[0], "?"), "pointer_id", a[p+0],
                  "scope", scope, "semantics", sem)
        i += n
    for var, d in decorations.items():
        print(" id", var, "set", d.get(34, "?"), "binding", d.get(33, "?"))


root = Path(sys.argv[1])
for h in targets:
    print(h)
    for ext in ("dxil", "spv", "txt"):
        path = root / (h+"."+ext)
        if not path.exists():
            print(" missing", ext)
            continue
        raw = path.read_bytes()
        print(" ", ext, len(raw), hashlib.sha256(raw).hexdigest())
        if ext == "dxil":
            value = 0xcbf29ce484222325
            for byte in raw:
                value = (value * 0x100000001b3 & 0xffffffffffffffff) ^ byte
            if value != int(h, 16):
                raise ValueError("DXIL hash mismatch")
        elif ext == "spv":
            inspect(raw)
