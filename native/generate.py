"""Embed the JSON presets without any runtime Python dependencies."""
import json
from pathlib import Path
import sys

def emit(x):
    if isinstance(x, list):
        return "{" + ",".join(map(emit, x)) + "}"
    return json.dumps(x, allow_nan=False)

root = Path(__file__).resolve().parents[1] / "Python"
files = sorted((root / "presets").glob("*.json"))
assert len(files) == 24
with open(sys.argv[1], "w", encoding="ascii") as out:
    print('#include "Bank.h"\nnamespace sdn { const Spec presets[roomCount] = {', file=out)
    for f in files:
        p = json.loads(f.read_text(encoding="utf-8"))
        pos = [[x/d for x,d in zip(pt,p["room"])] for pt in p["sources"]+[p["listener"]]]
        ms = p["diffusion_ms"]
        row = [p["name"], p["nodes"], ["Eco","Standard","High"].index(p["quality"]),
               len(ms), int(p["pattern"]=="Cardioid"), p["spin"], p["wander"],
               p["diffusion_gain"], p["wet_db"], p["output_db"], p["early_db"],
               p["late_db"], p["direct_db"], p["rt60"], p["angle"], p["mic_width"],
               p["room"], pos, ms+[25]*(4-len(ms)), p["absorption"], p["band_scale"],
               p["target_ratios"]]
        print(emit(row)+",", file=out)
    print("}; }", file=out)
