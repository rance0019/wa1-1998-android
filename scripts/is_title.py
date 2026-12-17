#!/usr/bin/env python3
import sys
from PIL import Image, ImageChops, ImageStat

ref = Image.open('/root/workspace/wa1-1998/title_ref.ppm').convert('RGB').crop((0, 0, 640, 210))
cur = Image.open(sys.argv[1]).convert('RGB').crop((0, 0, 640, 210))
m = ImageStat.Stat(ImageChops.difference(ref, cur)).mean
print(1 if sum(m) / 3 < 3.0 else 0)
