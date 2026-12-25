"""Check Windows factory entry points without opening an audio device."""
import ctypes as c
from pathlib import Path
import sys

folder = Path(sys.argv[1]).resolve()
vst = c.CDLL(str(folder / "SDNReverb.vst3/Contents/x86_64-win/SDNReverb.vst3"))
vst.GetPluginFactory.restype = c.c_void_p
assert vst.InitDll()
assert vst.GetPluginFactory()
assert vst.ExitDll()
print("VST3 factory OK")

ptr = c.c_void_p
class Entry(c.Structure):
    _fields_ = [("version", c.c_uint32*3),
                ("init", c.CFUNCTYPE(c.c_bool,c.c_char_p)),
                ("deinit", c.CFUNCTYPE(None)),
                ("factory", c.CFUNCTYPE(ptr,c.c_char_p))]

class Factory(c.Structure):
    _fields_ = [("count", c.CFUNCTYPE(c.c_uint32,ptr)),
                ("descriptor", c.CFUNCTYPE(ptr,ptr,c.c_uint32))]

path = folder / "SDNReverb.clap"
clap = c.CDLL(str(path))
entry = Entry.in_dll(clap, "clap_entry")
assert entry.init(str(path).encode())
factory = entry.factory(b"clap.plugin-factory")
assert factory
api = Factory.from_address(factory)
assert api.count(factory)==1 and api.descriptor(factory,0)
entry.deinit()
print("CLAP descriptor OK")
