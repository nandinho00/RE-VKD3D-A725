from pathlib import Path
import re,sys
p=Path(sys.argv[1]); t=p.read_text()
n=int(sys.argv[2]); width=int(sys.argv[3]); expected=int(sys.argv[4])
assert not re.search(r'VUID-|Validation Error|SYNC-HAZARD|VK_ERROR_DEVICE_LOST',t),t
assert re.search(r'[1-9][0-9]* tests executed \(0 failures',t),t
assert re.search(fr'ROUTE_RESULT .*expected={expected} actual={expected}\b',t),t
route=re.findall(r'ROUTE_VK (dispatch|barrier) base=(\d+)(?: groups=(\d+),1,1)?',t)
wanted=[]
for i in range(n):
    if i: wanted.append(('barrier',str(width*i),''))
    wanted.append(('dispatch',str(width*i),str(width)))
assert route==wanted, (route,wanted,t)
assert t.count('src_stage=800 dst_stage=800 src_access=400000000 dst_access=600000000.') == max(0,n-1),t
assert ('retired submission hash=b677d48c0873c782' in t)==bool(n),t
print(f'{p.stem}: PASS, {n} routed Vulkan dispatches, {max(n-1,0)} inter-batch barriers, retired={bool(n)}, readback={expected}')
