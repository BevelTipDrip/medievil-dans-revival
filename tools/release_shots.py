"""Release screenshots (used for 2.5.3). Needs numpy, Pillow and imagecodecs (its Ultra HDR encoder; installed into a
scratch folder with `py -3.14 -m pip install --target <dir> imagecodecs`, then PYTHONPATH=<dir>).
  1. powershell tools/jxr_raw.ps1 -In shot.jxr -Out shot.raw          (JXR -> scRGB float, 3840x2160)
  2. py -3.14 tools/release_shots.py shot.raw docs/screenshots/X/NN-name [y0,y1,x0,x1 gain]
     writes NN-name-sdr.jpg, NN-name-hdr.jpg (Ultra HDR, gain map) and, with a crop, NN-name-overlay.jpg (2x zoom,
     `gain` x brighter: the RTSS line and frame-time graph are dim in HDR captures; 2.5.3 used 270,620,1940,3480 6).

NVIDIA HDR screenshots (JXR decoded to scRGB float by jxr_raw.ps1) -> an SDR JPEG, an Ultra HDR (gain map) JPEG
and a zoomed crop of the overlay. scRGB: linear BT.709, 1.0 = 80 nits."""
import sys
import numpy as np
from PIL import Image
import imagecodecs

def srgb(v):
    v = np.clip(v, 0, 1)
    return np.where(v <= 0.0031308, v * 12.92, 1.055 * np.power(v, 1 / 2.4) - 0.055)

def tone(nits, white=140.0, peak=6.0):
    """Display-referred SDR from nits: `white` nits is SDR white before a soft shoulder that reaches 1.0 at
    `peak` x white."""
    v = np.maximum(nits, 0) / white
    return v * (1 + v / (peak * peak)) / (1 + v)* (1 + 1/peak*0)  # extended Reinhard

def main(raw, out_base, crop=None, gain=1.0, zoom=2):
    a = np.fromfile(raw, dtype=np.float32).reshape(2160, 3840, 4)[:, :, :3]
    nits = a * 80.0
    t = tone(nits); t = t / tone(np.array(140.0 * 6.0))  # 6 x white maps to 1.0
    sdr = (srgb(t) * 255 + 0.5).astype(np.uint8)
    Image.fromarray(sdr).save(out_base + '-sdr.jpg', quality=90, subsampling=0)
    hdr = np.concatenate([np.maximum(nits, 0) / 203.0, np.ones((2160, 3840, 1), np.float32)], axis=2).astype(np.float16)
    sdr_rgba = np.dstack([sdr, np.full((2160, 3840), 255, np.uint8)])
    data = imagecodecs.ultrahdr_encode(hdr, level=92, sdr=sdr_rgba, gamut='BT_709', transfer='LINEAR')
    open(out_base + '-hdr.jpg', 'wb').write(data)
    if crop:
        y0, y1, x0, x1 = crop
        c = tone(nits[y0:y1, x0:x1] * gain); c = c / tone(np.array(140.0 * 6.0))
        im = Image.fromarray((srgb(c) * 255 + 0.5).astype(np.uint8))
        im.resize((im.width * zoom, im.height * zoom), Image.LANCZOS).save(out_base + '-overlay.jpg', quality=92, subsampling=0)
    print(out_base, 'written;', len(data) // 1024, 'KiB hdr')

if __name__ == '__main__':
    raw, out = sys.argv[1], sys.argv[2]
    crop = tuple(int(x) for x in sys.argv[3].split(',')) if len(sys.argv) > 3 else None
    main(raw, out, crop, float(sys.argv[4]) if len(sys.argv) > 4 else 1.0)
