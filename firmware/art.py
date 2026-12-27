from PIL import Image,ImageDraw,ImageFilter,ImageFont
from pathlib import Path
import math
out=Path('target');out.mkdir(exist_ok=True)
im=Image.new('RGB',(960,540),'#080e26')
d=ImageDraw.Draw(im)
for x,y,color in [(135,240,'#793467'),(800,210,'#104d91'),(505,490,'#373c90')]:
 d.ellipse((x-182,y-158,x+182,y+158),fill=color)
im=im.filter(ImageFilter.GaussianBlur(96))
d=ImageDraw.Draw(im,'RGBA')
for i in range(120):
 d.line([(x,round(235+90*math.sin(x/157+i/102)+i)) for x in range(960)],fill=(120,208,255,round(117*math.exp(-i/37))),width=2)
im=im.filter(ImageFilter.GaussianBlur(4))
d=ImageDraw.Draw(im)
def label(draw,x,y,s,size):
 draw.text((x,y),s,font=ImageFont.truetype('DejaVuSans.ttf',size),anchor='mm',fill='#f5f9ff')
label(d,480,35,'P R I S M B O O T',18)
label(d,480,88,'Which system do you want to start?',36)
label(d,480,465,'←  →   Choose a card       Enter   Start',25)
label(d,480,504,'T   Text menu         Esc   Exit',19)
def emit(img):
 with (out/'art.bin').open('ab') as f:f.write(img.convert('RGB').tobytes('raw','BGRX'))
(out/'art.bin').write_bytes(b'')
emit(im)
for i,name in enumerate(['Ubuntu','Windows']):
 x=209+292*i
 logo=Image.open('../theme/icons/'+name.lower()+'.png').resize((90,90),Image.Resampling.LANCZOS)
 for selected in [False,True]:
  card=im.crop((x,152,x+250,402)).filter(ImageFilter.GaussianBlur(33)).convert('RGBA')
  mask=Image.new('L',card.size)
  ImageDraw.Draw(mask).rounded_rectangle((1,1,248,248),40,fill=255)
  overlay=Image.new('RGBA',card.size)
  g=ImageDraw.Draw(overlay)
  for y in range(250):g.line((0,y,249,y),fill=(170,208,255,int(8+83*(1-y/250)**4)))
  card=Image.blend(card,Image.new('RGBA',card.size,(5,15,41,255)),.42)
  card=Image.alpha_composite(card,overlay)
  g=ImageDraw.Draw(card)
  g.rounded_rectangle((1,1,248,248),40,outline='white' if selected else '#91a6cf',width=5 if selected else 2)
  card.paste(logo,(80,30),logo)
  label(g,125,166,name,34)
  if selected:label(g,125,211,'Press Enter',19)
  card.putalpha(mask);(out/'art.bin').open('ab').write(card.tobytes('raw','BGRA'))
