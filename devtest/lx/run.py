r"""Regression tests for MicroWeb on the HP 200LX, run in MAME (lxmame.py).

    python -X utf8 devtest/lx/run.py                 all tests, last line is ALL OK or FAILED
    python -X utf8 devtest/lx/run.py ime menu        only these
    python -X utf8 devtest/lx/run.py --update ime    accept the new pictures as the expected ones
    python -X utf8 devtest/lx/run.py --exe OLD.EXE   test another build

Every snap() is compared with devtest/lx/expected/TEST-NAME.png. On a difference the picture, the expected one
and the changed pixels are put side by side in devtest/out/lx/run/TEST/diff-NAME.png. Look at them before --update.
"""
import argparse
import os
import re
import sys
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lxmame import HERE, ROOT, OUT, boot, ensure_base, key, keys, loaded, settle, snap, status, typed  # noqa: E402
from PIL import Image, ImageChops  # noqa: E402

EXPECTED = os.path.join(HERE, 'expected')
JOBS = 2                # leaves the PC usable
MIN_STACK = 500         # bytes of the 2 KB stack that must never have been used


def folder(host, dos=''):
    return {dos + name.upper(): host + '/' + name for name in sorted(os.listdir(os.path.join(ROOT, host)))}


def page(name):
    return {name: 'devtest/pages/' + name}


def shot(name):
    return [settle(), snap(name)]


# The memory report, checked for errors and stack use rather than compared
MEMORY = [typed('m'), settle(), status('memory')]

# name: (files next to MICROWEB.EXE, command line, steps)
TESTS = {
    'start': ({}, '', [loaded(), snap('empty'), key('F1'), loaded(), snap('help'), key('F1'), loaded(), snap('back'), key('Tab')] + MEMORY),
    'home': (dict(folder('examples/portal', 'PORTAL\\'), **{'HOME.HTM': 'examples/HOME.HTM'}), '',
             [loaded(), snap('home'), key('Tab'), key('Enter'), loaded(), snap('portal'),
              key('PgDn'), shot('next'), key('End'), shot('end'), key('Backspace'), loaded(), snap('back')] + MEMORY),
    'sqkor': ({'SQKOR.HTM': 'examples/sqkor.htm'}, 'SQKOR.HTM',
              [loaded(), snap('top'), key('PgDn'), shot('next'), key('End'), shot('end')] + MEMORY),
    'english': ({'SQ.HTM': 'examples/sq.htm'}, 'SQ.HTM -nohangul',
                [loaded(), snap('top'), key('PgDn'), shot('next'), key('End'), shot('end')] + MEMORY),
    'utf8': (page('KOUTF8.HTM'), 'KOUTF8.HTM', [loaded(), snap('top'), key('PgDn'), shot('next'), key('End'), shot('end')]),
    'euckr': (page('KOEUCKR.HTM'), 'KOEUCKR.HTM', [loaded(), snap('top'), key('PgDn'), shot('next'), key('End'), shot('end')]),
    'lines': (page('EDGE.HTM'), 'EDGE.HTM', [loaded(), snap('top'), key('PgDn'), shot('next'), key('PgDn'), shot('more')]),
    # Typing 한글, taking it apart jamo by jamo, and sending a form
    'ime': (dict(page('FORM.HTM'), **page('RESULT.HTM')), 'FORM.HTM',
            [loaded(), key('F6'), key('Tab'), key('Tab'), key('Hangul'), shot('hangul'), keys('gksrmf'), shot('composing'),
             key('Backspace'), shot('backspace'), keys('f'), key('Hangul'), typed('abc'), shot('mixed'),
             key('Enter'), loaded(), snap('sent')]),
    'bigform': (dict(page('BIGFORM.HTM'), **page('RESULT.HTM')), 'BIGFORM.HTM',
                [loaded(), snap('form'), key('Tab'), key('Tab'), key('Tab'), key('Enter'), loaded(), snap('sent')] + MEMORY),
    'amp': (page('AMP.HTM'), 'AMP.HTM', [loaded(), snap('top')]),
    # Links that Tab scrolls into view
    'tab': (folder('examples/portal'), 'INDEX.HTM', [loaded()] + [key('Tab')] * 24 + [shot('down')] + [key('Shift+Tab')] * 14 + [shot('up'), key('Enter'), loaded(), snap('news')]),
    'menu': (page('SAMPLE.HTM'), 'SAMPLE.HTM',
             [loaded(), key('F10'), shot('file'), key('Right'), key('Right'), shot('view'), key('Esc'), shot('closed'),
              key('F8'), loaded(), snap('larger'), key('F7'), loaded(), key('F7'), loaded(), snap('smaller'), key('F8'), loaded(),
              key('F2'), shot('inverted'), key('F2'), key('F3'), shot('nobars')]),
}


def compare(test, out, name, update):
    got_path = os.path.join(out, name + '.png')
    want_path = os.path.join(EXPECTED, '%s-%s.png' % (test, name))
    if not os.path.exists(got_path):
        return name + ': no picture'
    got = Image.open(got_path).convert('L').point(lambda v: 255 if v > 96 else 0, '1')
    if update:
        os.makedirs(EXPECTED, exist_ok=True)
        got.save(want_path, optimize=True)
        return None
    if not os.path.exists(want_path):
        return name + ': nothing to compare with, use --update'
    want = Image.open(want_path).convert('1')
    if got.size == want.size and not ImageChops.logical_xor(got, want).getbbox():
        return None
    sheet = Image.new('1', (640, 620), 1)
    sheet.paste(got, (0, 0))
    sheet.paste(want, (0, 210))
    if got.size == want.size:
        sheet.paste(ImageChops.logical_xor(got, want), (0, 420))
    path = os.path.join(out, 'diff-%s.png' % name)
    sheet.save(path)
    return '%s: differs, see %s' % (name, os.path.relpath(path, ROOT))


def run(test, update, program):
    files, args, steps = TESTS[test]
    result = boot(test, files, args, steps, program=program)
    problems = list(result.problems)
    names = []
    for step in steps:
        names += [s[5:] for s in (step if isinstance(step, list) else [step]) if s.startswith('snap ')]
    if not problems:
        problems += [p for p in (compare(test, result.out, n, update) for n in names) if p]
    if 'memory' in result.status:
        report = result.status['memory'][0]
        m = re.search(r'Err:(\d+) Stack:(\d+)/', report)
        if not m or m.group(1) != '0' or int(m.group(2)) < MIN_STACK:
            problems.append('memory report: ' + report)
    return test, result, names, problems


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('tests', nargs='*')
    ap.add_argument('--update', action='store_true')
    ap.add_argument('--exe')
    args = ap.parse_args()
    names = args.tests or list(TESTS)
    program = {'MICROWEB.EXE': os.path.abspath(args.exe)} if args.exe else None
    unknown = [n for n in names if n not in TESTS]
    if unknown:
        sys.exit('no such test: %s (have %s)' % (' '.join(unknown), ' '.join(TESTS)))
    ensure_base()
    failed = []
    with ThreadPoolExecutor(JOBS) as pool:
        for test, result, shots, problems in pool.map(lambda n: run(n, args.update, program), names):
            print('%-8s %-6s %2d pictures %5.1f s  %s' % (test, 'FAILED' if problems else 'updated' if args.update else 'ok',
                                                          len(shots), result.seconds, result.status.get('memory', [''])[0]))
            for p in problems:
                print('    ' + p)
            if problems:
                failed.append(test)
    print('FAILED ' + ' '.join(failed) if failed else 'ALL OK')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
