#!/bin/sh
# the screens the app test took, as PNGs at twice the size (Pillow)
cd "$(dirname "$0")/../build"
python3 -c "
import glob
from PIL import Image
for f in glob.glob('*.ppm'): Image.open(f).resize((480,480),0).save(f[:-3]+'png')"
