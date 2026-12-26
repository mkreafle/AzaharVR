#!/usr/bin/env python3
# Copyright 2026 AzaharVR contributors
# Licensed under GPLv3 or any later version
# Refer to the license.txt file included.

"""Draws Azahar Lightgun's library art ("Western sunset") into steam-frame/art from
azahar-lightgun-lockup.svg: portrait, wide, hero, logo and the icons. Needs ImageMagick with librsvg."""
import base64, os, re, subprocess, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.dirname(HERE)
TMP = tempfile.mkdtemp()
LOCKUP = open(os.path.join(HERE, "azahar-lightgun-lockup.svg")).read()


def without(svg, group):
    """The lockup without one of its groups: the flower (layer2) or the words (layer1-5)."""
    a = svg.rindex("<g", 0, svg.index(f'id="{group}"'))
    depth = 0
    for m in re.finditer(r"<g\b|</g>", svg[a:]):
        depth += -1 if m.group() == "</g>" else 1
        if depth == 0:
            return svg[:a] + svg[a + m.end():]


def magick(*args):
    subprocess.run(["magick", *args], check=True)


def part(name, svg):
    src, png = os.path.join(TMP, name + ".svg"), os.path.join(TMP, name + ".png")
    open(src, "w").write(svg)
    magick("-background", "none", "-density", "600", src, "-depth", "8", "-trim", "+repage", png)
    return png


def uri(png):
    return "data:image/png;base64," + base64.b64encode(open(png, "rb").read()).decode()


IM = {"t_words": uri(part("words", without(LOCKUP, "layer2"))),
      "t_flower": uri(part("flower", without(LOCKUP, "layer1-5")))}


def img(k,x,y,w,h,extra=''): return f'<image x="{x}" y="{y}" width="{w}" height="{h}" href="{IM[k]}" {extra}/>'
def flower(cx,cy,w,k='t_flower'):
    h=w*922/821; return img(k,cx-w*.484,cy-h*.488,w,h)
def cross(cx,cy,r,col,out,sw,glow=''):
    def g(c,w):
        s=f'<circle cx="{cx}" cy="{cy}" r="{r}" fill="none" stroke="{c}" stroke-width="{w}"/>'
        for dx,dy in((1,0),(-1,0),(0,1),(0,-1)):
            s+=f'<line x1="{cx+dx*r*.82}" y1="{cy+dy*r*.82}" x2="{cx+dx*r*1.2}" y2="{cy+dy*r*1.2}" stroke="{c}" stroke-width="{w}" stroke-linecap="round"/>'
        return s
    return f'<g {glow}>'+g(out,sw*2.1)+'</g>'+g(col,sw)
# picture: width, height, the flower's middle and width, where the words go
LAY={'hero':(1920,620,1400,300,0,None),'portrait':(600,900,300,285,380,(65,560,470)),'wide':(920,430,235,212,270,(450,84,420)),'icon':(512,512,256,256,335,None)}
def words(p): return img('t_words',p[0],p[1],p[2],p[2]*865/1386) if p else ''
def sun(W,H,cx,cy,fw,wp):
    r=fw*.6; R=r*1.32
    s='<linearGradient id="g" x2="0" y2="1"><stop stop-color="#4a1452"/><stop offset=".45" stop-color="#d6424f"/><stop offset=".8" stop-color="#ffa44a"/><stop offset="1" stop-color="#ffd27a"/></linearGradient><linearGradient id="u" x2="0" y2="1"><stop stop-color="#fff2a8"/><stop offset="1" stop-color="#ff7a3c"/></linearGradient>'
    s+=f'<rect width="{W}" height="{H}" fill="url(#g)"/><clipPath id="c">'+f'<rect x="0" y="{cy-R}" width="{W}" height="{R}"/>'
    y=cy; 
    for i in range(8): h=R/8; s+=f'<rect x="0" y="{cy+i*h+h*.08*i}" width="{W}" height="{h*(1-.08*i)}"/>'
    s+=f'</clipPath><circle cx="{cx}" cy="{cy}" r="{R}" fill="url(#u)" clip-path="url(#c)"/>'
    k=W/600 if W<H else 1; b=H*.9
    s+=f'<path d="M0 {b} L{W*.1} {b} L{W*.13} {b-70*k} L{W*.3} {b-70*k} L{W*.33} {b-18*k} L{W*.62} {b-18*k} L{W*.66} {b-95*k} L{W*.86} {b-95*k} L{W*.9} {b-8*k} L{W} {b-8*k} V{H} H0Z" fill="#6b1d3f" opacity=".85"/><rect y="{b}" width="{W}" height="{H}" fill="#33102e"/>'
    for x,h in((W*.04,120*k),(W*.95,(150 if W<=H else 62)*k)):
        t=15*k; s+=f'<g stroke="#33102e" stroke-width="{t}" stroke-linecap="round" stroke-linejoin="round" fill="none"><path d="M{x} {b+9} V{b-h}"/><path d="M{x} {b-h*.35} h{-t*2} v{-h*.3}"/><path d="M{x} {b-h*.48} h{t*2} v{-h*.28}"/></g>'
    return s+cross(cx,cy,r,'#fff6d6','#33102e',fw*.026)+flower(cx,cy,fw)+words(wp)
def hero(W,H,cx,cy,fw,wp):
    s=sun(W,H,cx,cy,390,None); a=s.index('<g ><circle'); return s[:a]


for k, (W, H, *l) in LAY.items():
    f = os.path.join(TMP, k + ".svg")
    open(f, "w").write(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W*2}" height="{H*2}" viewBox="0 0 {W} {H}">'
                       + (hero if k == "hero" else sun)(W, H, *l) + "</svg>")
    magick(f, "-resize", f"{W}x{H}!", "-depth", "8", "-strip", os.path.join(OUT, k + ".png"))
for n in (64, 128, 256):
    magick(os.path.join(OUT, "icon.png"), "-resize", f"{n}x{n}", "-strip", os.path.join(OUT, f"icon-{n}.png"))
magick(part("lockup", LOCKUP), "-resize", "1360x523", "-background", "none", "-gravity", "center",
       "-extent", "1400x563", "-strip", os.path.join(OUT, "logo.png"))
