# Usage: render.py out.png  -> contact sheet of every crab state over time
import json, subprocess, sys
from PIL import Image, ImageDraw
names = ["Idle","Thinking","Coding","GitPush","BugHunt","Terminal","Reading","Compacting","Music","CoffeeBreak","Workout","Dance","Eureka","Juggling","PingPong","RainyDay","RocketLaunch","MatrixRain","Scanning","LaserFocus","MagicTrick","HeartLove","FireBreath","SnoozeYawn","Celebrate","Sleeping","Walk"]
COLS, SEC = 12, 3.0
P, G = 9, 6  # pixel size, gap between frames
cell = 8*P + G
img = Image.new("RGB", (130 + COLS*cell, len(names)*cell + 10), (18,18,22))
d = ImageDraw.Draw(img)
for si, nm in enumerate(names):
    idx, tilt = (0, 0.6) if nm == "Walk" else (si, 0.0)
    frames = json.loads(subprocess.check_output(["./sim", str(idx), str(SEC), str(tilt)]))
    d.text((6, si*cell + 30), nm, fill=(220,220,220))
    for c in range(COLS):
        fr = frames[int(c * (len(frames)-1) / (COLS-1))]
        ox, oy = 130 + c*cell, si*cell + 5
        for i, (r,g,b) in enumerate(fr):
            y, x = divmod(i, 8)
            col = tuple(min(255, int(v/11*255)) for v in (r,g,b))
            if col == (0,0,0): col = (34,34,40)
            d.rectangle([ox+x*P, oy+y*P, ox+x*P+P-2, oy+y*P+P-2], fill=col)
img.save(sys.argv[1])
