# python blender/pack.py <folder with <hero>/<hero>_sheet.png>   Puts the finished sheets into models/ and makes the row of cards for the menu.
import os, sys
from PIL import Image
SRC, OUT = sys.argv[1], os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'models')
HEROES = ['pudge', 'sf', 'terror', 'marci', 'agnes', 'nagant', 'brood']   # the order of skin.h
CELL = 384
cards = Image.new('RGBA', (CELL * 8, CELL))
for i, h in enumerate(HEROES):
    im = Image.open(os.path.join(SRC, h, h + '_sheet.png')).convert('RGBA'); assert im.size == (CELL * 8, CELL * 10), h
    clear = im.getchannel('A').point(lambda a: 255 if a else 0)          # nothing hides under transparent pixels, the file gets smaller
    im = Image.composite(im, Image.new('RGBA', im.size), clear)
    im.save(os.path.join(OUT, h + '_sheet.png'), optimize=True); cards.paste(im.crop((0, 0, CELL, CELL)), (CELL * (i + 1), 0))
    print(h, os.path.getsize(os.path.join(OUT, h + '_sheet.png')) // 1024, 'KB')
cards.save(os.path.join(OUT, 'skin_cards.png'), optimize=True)
