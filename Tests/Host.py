"""Smoke test the compiled plug-in through a real VST3 host."""
from pathlib import Path
import sys
import numpy as np
from pedalboard import load_plugin
path=str(Path(sys.argv[1]).resolve())
if sys.platform=='win32':
    import ctypes
    path=str(Path(path)/'Contents'/'x86_64-win'/'Tone Lab One.vst3')
    assert Path(path).stat().st_size>100000
    module=ctypes.CDLL(path)
    assert module.GetPluginFactory
    print("Loaded Windows VST3 factory",path,flush=True)
def guitar(sr):
    t=np.arange(int(sr*1.4))/sr
    tone=np.sin(2*np.pi*119*t)+.45*np.sin(2*np.pi*242*t)
    return np.asarray(tone*(.065+.28*(t>.36))*(t<.95),dtype=np.float32)
fx=load_plugin(path)
assert len(fx.parameters['rig'].valid_values)==11
for sr in [44100,48000,96000]:
    x=guitar(sr)
    for block in [64,257]:
        def run():
            y=fx(np.stack([x,x]),sr,buffer_size=block)
            assert np.isfinite(y).all() and .001<np.max(abs(y))<=1
            return y
        fx.rainger_x=False
        clean=run()
        fx.rainger_x=True
        wet=run()
        assert np.std(clean-wet)>.005
        fx.rainger_send=0
        silent=run()
        assert np.std(clean-silent)<.003, np.std(clean-silent)
        fx.rainger_send=1
        fx.rainger_x=False
        fx.porta_fader=-12
        quiet=run()
        assert np.std(quiet)<np.std(clean)*.45
        fx.porta_fader=0
        fx.second_rig='Drift'
        stack=run()
        assert np.std(stack-clean)>.003
        fx.second_rig='Off'
        print(sr,block,'passed')
fx.second_rig='Mood'
fx.porta_mid_db=3.5
fx.rainger_x=True
fx.rainger_send=.68
fx.flanger=.21
state=fx.raw_state
other=load_plugin(path)
other.raw_state=state
assert other.second_rig=='Mood' and other.rainger_x and abs(other.rainger_send-.68)<.001
assert abs(other.porta_mid_db-3.5)<.01 and abs(other.flanger-.21)<.001
print("Reopened session passed")
