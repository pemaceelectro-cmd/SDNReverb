"""Check the first 125 ms of the Chamber Neutral impulse against Python."""
from pathlib import Path
import sys
import types
import json
import inspect
import numpy as np

root = Path(__file__).resolve().parents[1] / "Python"
sys.path.insert(0, str(root))
try:
    import numba
except ImportError:
    sys.modules["numba"] = types.SimpleNamespace(njit=lambda **kwargs: lambda f: f)
from dsp import SDN

p = json.loads((root / "presets/chamber_neutral.json").read_text())
model = SDN(48000, 2, **{k:v for k,v in p.items() if k in inspect.signature(SDN).parameters})
x = np.zeros((6000,2), dtype=np.float32)
x[0,0] = 1
y = model.run(x)
native = np.fromfile(sys.argv[1], dtype=np.float32).reshape(2,-1).T[:len(y)]
error = np.max(np.abs(y-native))
print("Maximum absolute error:", error)
assert error < 1e-5
