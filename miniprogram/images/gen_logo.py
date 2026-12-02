# -*- coding: utf-8 -*-
"""生成小程序头像：无障碍设施体检（深绿 + 国际无障碍符号 + 体检对勾徽章）
运行：python gen_logo.py   输出：app-logo.png (512x512)
"""
from PIL import Image, ImageDraw, ImageFont
import os

S = 2048          # 超采样画布，缩小后边缘平滑
OUT = 512
HERE = os.path.dirname(os.path.abspath(__file__))

# 主题色（与小程序 app.wxss 深绿一致）
C_DARK = (24, 68, 54)
C_GREEN = (42, 122, 96)
C_GOLD = (255, 193, 74)

# 1) 垂直渐变背景
grad = Image.new('RGB', (S, S))
d = ImageDraw.Draw(grad)
for y in range(S):
    t = y / (S - 1)
    rgb = tuple(int(C_DARK[i] * (1 - t) + C_GREEN[i] * t) for i in range(3))
    d.line([(0, y), (S, y)], fill=rgb)

# 2) 圆角矩形遮罩
mask = Image.new('L', (S, S), 0)
ImageDraw.Draw(mask).rounded_rectangle([0, 0, S - 1, S - 1], radius=int(S * 0.225), fill=255)
img = Image.new('RGBA', (S, S), (0, 0, 0, 0))
img.paste(grad, (0, 0), mask)
d = ImageDraw.Draw(img)

# 3) 中心白色圆盘（承载无障碍符号）
cx, cy = S * 0.5, S * 0.47
r = S * 0.305
d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=(255, 255, 255, 255))

# 4) 国际无障碍符号 ♿（Segoe UI Symbol 单色字形）
font_path = None
for p in [r'C:\Windows\Fonts\segoeuisymbol.ttf',
          r'C:\Windows\Fonts\seguiemj.ttf',
          '/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf']:
    if os.path.exists(p):
        font_path = p
        break

if font_path:
    font = ImageFont.truetype(font_path, int(S * 0.40))
    bb = d.textbbox((0, 0), '\u267f', font=font)
    tw, th = bb[2] - bb[0], bb[3] - bb[1]
    x = cx - tw / 2 - bb[0]
    y = cy - th / 2 - bb[1]
    d.text((x, y), '\u267f', font=font, fill=C_DARK + (255,))
else:
    # 回退：几何绘制轮椅人形 + 轮子
    u = S * 0.014
    lr = int(S * 0.20)  # 轮半径
    wheel_c = (cx - S * 0.02, cy + S * 0.10)
    d.ellipse([wheel_c[0] - lr, wheel_c[1] - lr, wheel_c[0] + lr, wheel_c[1] + lr],
              outline=C_DARK + (255,), width=int(S * 0.028))
    hr = S * 0.048
    d.ellipse([cx - hr, cy - S * 0.20 - hr, cx + hr, cy - S * 0.20 + hr], fill=C_DARK + (255,))
    d.line([(cx, cy - S * 0.15), (cx, cy + S * 0.02), (cx + S * 0.16, cy + S * 0.02)],
           fill=C_DARK + (255,), width=int(S * 0.036), joint='curve')
    d.line([(cx + S * 0.16, cy + S * 0.02), (cx + S * 0.16, cy + S * 0.18)],
           fill=C_DARK + (255,), width=int(S * 0.036))

# 5) 右上角金色体检徽章 + 白色对勾
bx, by, br = S * 0.815, S * 0.185, S * 0.118
d.ellipse([bx - br, by - br, bx + br, by + br], fill=C_GOLD + (255,))
w = int(S * 0.028)
d.line([(bx - br * 0.45, by + br * 0.02), (bx - br * 0.08, by + br * 0.38), (bx + br * 0.52, by - br * 0.38)],
       fill=(255, 255, 255, 255), width=w, joint='curve')

# 6) 缩小输出
img = img.resize((OUT, OUT), Image.LANCZOS)
path = os.path.join(HERE, 'app-logo.png')
img.save(path, 'PNG')
print('saved:', path, img.size, os.path.getsize(path), 'bytes')
