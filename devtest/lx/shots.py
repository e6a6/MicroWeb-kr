r"""Takes the pictures of the README again, in MAME:  python -X utf8 devtest/lx/shots.py

They go to screenshots\ in the root of the repository, in the colours of the LCD.
"""
import os
import sys
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lxmame import ROOT, boot, ensure_base, key, keys, loaded, settle, snap  # noqa: E402
from run import TESTS, folder  # noqa: E402
from PIL import Image  # noqa: E402

PORTAL = dict(folder('examples/portal', 'PORTAL\\'), **{'HOME.HTM': 'examples/HOME.HTM'})
OPEN = [loaded(), key('Tab'), key('Enter'), loaded()]

SHOTS = {
    'shot1': (PORTAL, '', OPEN + [snap('portal'), key('F10'), settle(), key('Right'), key('Right'), settle(), snap('menu')]),
    # Down to the search box, which is the third link or field on the screen by then
    'shot2': (PORTAL, '', OPEN + [key('PgDn'), settle(), snap('categories'), key('PgDn'), settle(), key('PgDn'), settle(),
                                  key('Tab'), settle(), key('Tab'), settle(), key('Tab'), settle(), key('Hangul'),
                                  keys('gksrmf'), key('Space'), keys('dlqfur'), settle(), snap('input')]),
    'shot3': (TESTS['sqkor'][0], 'SQKOR.HTM', [loaded(), key('PgDn'), settle(), snap('article')]),
}


def main():
    ensure_base()
    target = os.path.join(ROOT, 'screenshots')
    os.makedirs(target, exist_ok=True)
    with ThreadPoolExecutor(2) as pool:
        results = list(pool.map(lambda n: boot(n, *SHOTS[n]), SHOTS))
    for r in results:
        if r.problems:
            sys.exit(1)
        for name in os.listdir(r.out):
            if name.endswith('.png'):
                Image.open(os.path.join(r.out, name)).convert('RGB').quantize(2).save(os.path.join(target, name), optimize=True)


if __name__ == '__main__':
    main()
