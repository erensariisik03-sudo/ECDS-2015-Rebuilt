"""Rebuild the small native UI glyph atlas from DejaVu Sans (see font license)."""
from pathlib import Path
from PIL import Image,ImageFont,ImageDraw
root=Path(__file__).resolve().parents[1]
font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',30)
im=Image.new('RGBA',(512,512));d=ImageDraw.Draw(im);adv=[]
for k in range(95):
 ch=chr(k+32);x=(k%16)*32;y=(k//16)*48
 d.text((x,y-6),ch,font=font,fill='white',anchor='la');adv.append(font.getlength(ch))
d.rectangle((510,510,511,511),fill='white');im.save(root/'assets/ui_font.png')
(root/'src/font_metrics.hpp').write_text('#pragma once\nnamespace extreme { inline constexpr float font_advance[]={'+','.join(str(x)+'f' for x in adv)+'}; }\n')
