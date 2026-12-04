#!/usr/bin/env python3
"""Render eight arcade worlds using the real C++ renderer and native framebuffer.
Fonts are approximate overlays, not screenshots from the physical T-Display.
Space Shooter joins Tetris and Traffic Racer in the portrait fixtures.
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import subprocess
root=Path(__file__).resolve().parents[2]
out=root/'docs'
out.mkdir(exist_ok=True)
exe=Path('/tmp/blocky-arcade-v68-preview')
subprocess.run(['g++','-std=c++17','-O2','-Wall','-Wextra','-Werror','-I'+str(root/'include'),
                '-I'+str(root/'test/native/stubs'),
                *(str(root/'src'/f) for f in ['BirdGame.cpp','DinoGame.cpp','StackGame.cpp',
                  'TetrisGame.cpp','ShooterGame.cpp','RacingGame.cpp', 'Renderer.cpp','BatteryGauge.cpp']),
                str(root/'test/native/preview.cpp'),'-o',str(exe)],check=True)
subprocess.run([str(exe),str(out)],check=True)
font_path='/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf'
for p in sorted(out.glob('*.ppm')):
    im=Image.open(p).convert('RGB')
    draw=ImageDraw.Draw(im)
    labels=p.with_suffix('.txt').read_text().splitlines()
    if p.stem.startswith('world_'):
        assert any(row.endswith('|56%') for row in labels), f'Missing battery in {p.name}'
    if p.stem in ('world_6','world_7','world_8'):
        assert im.size == (135,240), f'Expected portrait framebuffer: {p.stem}: {im.size}'
    if p.stem in ('menu_page_1_foundry','menu_page_2_tetris'):
        number_lines=[line for line in labels if line.split('|')[1]=='10' and line.split('|')[3]=='1' and line.split('|')[-1].isdigit()]
        expected_count=5 if p.stem=='menu_page_1_foundry' else 3
        assert len(number_lines)==expected_count, f'Incorrect visible entry count: {p.stem}: {number_lines}'
        expected='12345' if p.stem=='menu_page_1_foundry' else '678'
        assert ''.join(line.split('|')[-1] for line in number_lines)==expected, f'Incorrect page entries: {p.stem}'
        assert any(row.endswith('|TCG') and row.split('|')[3]=='2' for row in labels), 'Menu must have branded header'
        # The 14-pixel glyphs are rasterized by C++ (not captured as stub text); confirm
        # a significant count of near-white on-screen pixels in the list body.
        rgb=im.crop((47,23,204,115))
        rich=sum(1 for pixel in rgb.get_flattened_data() if min(pixel)>185)
        assert rich>650, f'Missing rasterized large menu text: {rich}'

    if p.stem.startswith('oscar_'):
        assert any(row.endswith('|Oscar') and row.split('|')[3]=='4' for row in labels), 'Oscar larger font'
    for line in labels:
        align,x,y,size,c,text=line.split('|',5)
        align,x,y,size,c=map(int,(align,x,y,size,c))
        rgb=(((c>>11)&31)*255//31,((c>>5)&63)*255//63,(c&31)*255//31)
        font=ImageFont.truetype(font_path,{1:8,2:13,4:22}.get(size,13))
        anchor=('la','ma','ra')[align]
        draw.text((x,y),text,font=font,fill=rgb,anchor=anchor)
    # Always keep native portrait/landscape image orientation for review.
    im.resize((im.width*3,im.height*3),Image.Resampling.NEAREST).save(p.with_suffix('.png'),optimize=True)
    p.with_suffix('.txt').unlink()
    p.unlink()
labels=['BIRD · MEADOW','BIRD · NETHER','DINO · BADLANDS','DINO · MOONBASE',
        'TOWER · FOUNDRY','TETRIS · PORTRAIT','SPACE SHOOTER · PORTRAIT','TRAFFIC RACER · PORTRAIT']
colors=['#8de873','#ff8658','#f9b56a','#95ecb6','#f781e6','#74b7ff','#53e3db','#ffd45b']
cellw,cellh=400,285
margin=24
width=4*cellw+5*margin
height=2*(cellh+44)+130
panel=Image.new('RGB',(width,height),'#101827')
paint=ImageDraw.Draw(panel)
title=ImageFont.truetype(font_path,28)
labelFont=ImageFont.truetype(font_path,17)
paint.text((margin+8,15),'BLOCKY ARCADE / ESP32 T-DISPLAY',font=title,fill='#f7f6f1')
paint.text((margin+8,60),'8 OPTIONS  ·  5 PER MENU PAGE  ·  30s OSCAR / 60s DEEP SLEEP',font=labelFont,fill='#a5bcd0')
for i,label in enumerate(labels):
    col,row=i%4,i//4
    x=margin+(cellw+margin)*col
    y=110+(cellh+44)*row
    im=Image.open(out/f'world_{i+1}.png').convert('RGB')
    targeth=cellh
    targetw=int(im.width*targeth/im.height)
    if targetw>cellw:
        targetw=cellw
        targeth=int(im.height*targetw/im.width)
    scaled=im.resize((targetw,targeth),Image.Resampling.NEAREST)
    px=x+(cellw-targetw)//2
    py=y+(cellh-targeth)//2
    panel.paste(scaled,(px,py))
    paint.rectangle((x-1,y-1,x+cellw+1,y+cellh+1),outline=colors[i],width=2)
    paint.text((x+8,y+cellh+8),f'{i+1}. {label}',font=labelFont,fill=colors[i])
panel.save(out/'eight-options-preview.png',optimize=True)
print('PASS: eight C++ renderer previews, five/three-row menu pagination, two Oscar orientations')
