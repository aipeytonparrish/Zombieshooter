# A film strip: the middle of each picture, side by side, numbered. Take the pictures 0.2 s of game time apart (-UseFixedTimeStep -FPS=30, zs.Soldier.Course 1, zs.Soldier.Cam 3).
#   <python with Pillow> Tools/Test/strip.py out.jpg columns width height pictures...
import sys
from PIL import Image,ImageDraw
out,cols,w,h=sys.argv[1],int(sys.argv[2]),int(sys.argv[3]),int(sys.argv[4]); F=sys.argv[5:]; s=Image.new("RGB",(cols*w,-(-len(F)//cols)*h))
for i,f in enumerate(F):
    a=Image.open(f).convert("RGB"); W,H=a.size; k=h/(H*0.86); a=a.crop((int(W/2-w/k/2),int(H*0.14),int(W/2+w/k/2),H)).resize((w,h)); s.paste(a,((i%cols)*w,i//cols*h)); ImageDraw.Draw(s).text((i%cols*w+4,i//cols*h+3),str(i),fill=(255,40,40))
s.save(out,quality=85)
