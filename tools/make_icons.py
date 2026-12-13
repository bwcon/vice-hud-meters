"""Draws the default marker icons of HUD Meters into icons-default. They are our own drawings, not pictures of the game.

  python tools/make_icons.py
"""
from pathlib import Path

from get_icons import png

INK = '#1d1b26'


def svg(body):
    return '<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64" viewBox="0 0 64 64">%s</svg>' % body


def face(skin, horn, eyes, mouth, extra=''):
    return svg('<g stroke="%s" stroke-width="3" stroke-linejoin="round"><path fill="%s" d="M12 27Q5 15 11 4Q15 14 26 15ZM52 27Q59 15 53 4Q49 14 38 15Z"/>'
               '<circle cx="32" cy="37" r="23" fill="%s"/></g><path d="M16 28Q24 18 37 18" fill="none" stroke="#fff" stroke-opacity=".35" stroke-width="3" stroke-linecap="round"/>%s%s%s' %
               (INK, horn, skin, eyes, mouth, extra))


def heart(fill, extra=''):
    shape = 'M32 58C10 42 5 31 5 21C5 11 12 6 19 6C25 6 30 9 32 14C34 9 39 6 45 6C52 6 59 11 59 21C59 31 54 42 32 58Z'
    return svg('<defs><linearGradient id="h" x1="0" y1="0" x2="1" y2="1">%s</linearGradient><clipPath id="c"><path d="%s"/></clipPath></defs>'
               '<path d="%s" fill="url(#h)"/><g clip-path="url(#c)">%s</g><path d="%s" fill="none" stroke="%s" stroke-width="3.5" stroke-linejoin="round"/>'
               '<path d="M12 21Q12 13 19 12" fill="none" stroke="#fff" stroke-opacity=".5" stroke-width="3" stroke-linecap="round"/>' %
               (''.join('<stop offset="%g" stop-color="%s"/>' % s for s in fill), shape, shape, extra, shape, INK))


def line(d, width=3.5, color=INK):
    return '<path d="%s" fill="none" stroke="%s" stroke-width="%g" stroke-linecap="round" stroke-linejoin="round"/>' % (d, color, width)


def dots(y, r=3, color=INK):
    return '<circle cx="23" cy="%g" r="%g" fill="%s"/><circle cx="41" cy="%g" r="%g" fill="%s"/>' % (y, r, color, y, r, color)


ANGRY = line('M16 29L28 34M48 29L36 34')
TEETH = '<rect x="20" y="44" width="24" height="9" rx="4" fill="#fff" stroke="%s" stroke-width="3"/>' % INK + line('M28 45V52M36 45V52', 2)
EVIL = line('M15 28L28 35M49 28L36 35', 4) + dots(38, 3.4, '#ff2d3d')
GREY, DARK = '#8e8fbc', '#5f6080'
CRACK1 = line('M33 15L30 22L35 26', 3)
CRACK2 = line('M33 15L30 22L35 26L30 32L34 40L31 46', 3)
BREAK = line('M33 13L27 24L37 31L30 43', 4)
FLAME = '<path d="M14 60Q10 46 20 36Q21 43 26 44Q25 32 35 25Q34 35 41 39Q44 37 44 33Q54 45 46 60Z" fill="#ffd54a"/><path d="M25 60Q23 51 32 44Q33 51 38 53Q40 57 38 60Z" fill="#ff9a3c"/>'

ICONS = {
    'profile-0': face(GREY, DARK, EVIL, line('M23 50H41')),
    'profile-1': face('#aa5dd4', '#5b1e85', ANGRY + dots(37), TEETH),
    'profile-2': face('#ffc289', '#e3883b', ANGRY + dots(38), line('M24 51Q32 44 40 51')),
    'profile-3': face('#ffde98', '#fea85f', line('M17 33H28M36 33H47') + dots(37), line('M25 48Q32 52 40 46')),
    'profile-warning-1': face(GREY, DARK, EVIL, line('M23 50H41'), CRACK1),
    'profile-warning-2': face(GREY, DARK, EVIL, line('M23 50H41'), CRACK2),
    'profile-warning-3': face('#6b7c88', '#46545e', line('M15 28L28 35M49 28L36 35', 4) + dots(39, 3.4), line('M24 52Q32 46 40 52'), CRACK2 + line('M12 40L19 43L17 50M52 38L46 43L49 49', 2.5)),
    'relationship-0': heart([(0, '#9d9ed0'), (1, '#6f70a3')], BREAK),
    'relationship-1': heart([(0, '#9293c6'), (.45, '#9d84b4'), (1, '#d9657f')], line('M33 13L28 23L36 29L33 35', 4)),
    'relationship-2': heart([(0, '#f2669a'), (1, '#d63a72')]),
    'relationship-3': heart([(0, '#ff6fa8'), (1, '#e0356f')], FLAME),
}

if __name__ == '__main__':
    folder = Path(__file__).resolve().parent.parent / 'icons-default'
    folder.mkdir(exist_ok=True)
    for name, picture in ICONS.items():
        png(picture, folder / (name + '.png'), 64, 64)
        print(name)
