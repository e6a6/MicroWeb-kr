r"""Runs MicroWeb on the MAME HP 200LX (real BIOS, ROM DOS 5 and SysMgr) and collects LCD pictures.

The emulator is a separate project and is only read: ..\mame-hp200lx, or HP200LX_MAME. It holds HP's ROM,
so neither it nor anything made from it (the machine state in devtest\out\lx) belongs in this repository.

    result = boot('sqkor', {'SQKOR.HTM': 'examples/sqkor.htm'}, 'SQKOR.HTM', [loaded(), snap('top'), key('PgDn'), settle(), snap('next')])

Times are emulated seconds. The machine is a stock speed 7.92 MHz 200LX with 8 MB (C: about 7.5 MB).
"""
import os
import shutil
import subprocess
import sys
import time

sys.dont_write_bytecode = True      # the emulator's folder is not ours to write in

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(ROOT, 'devtest', 'out', 'lx')
BASE = os.path.join(OUT, 'golden')
STAMP = os.path.join(BASE, 'MAME.txt')
MAME_DIR = os.path.abspath(os.environ.get('HP200LX_MAME') or os.path.join(ROOT, '..', 'mame-hp200lx'))
MAME = os.path.join(MAME_DIR, 'mame', 'hp200lx.exe')

# What MicroWeb needs in the Palmtop CGA mode (-video=b)
PROGRAM = {
    'MICROWEB.EXE': 'project/DOS/MicroWeb.exe',
    'DEFAULT.DAT': 'Default.dat',
    'HAN1.FNT': 'HAN1.FNT',
    'HAN2.FNT': 'HAN2.FNT',
    'HAN3.FNT': 'HAN3.FNT',
}

# Keys that MicroWeb uses, as they are on the 200LX keyboard
KEYS = {
    'Up': ':KBR5|Up', 'Down': ':KBR4|Down', 'Left': ':KBR4|Left', 'Right': ':KBR4|Right',
    'Enter': ':KBR1|Enter', 'Esc': ':KBR7|Esc', 'Tab': ':KBR4|Tab', 'Backspace': ':KBR5|Backspace',
    'Del': ':KBR4|Del', 'Space': ':KBR3|Space',
    'Shift': ':KBX|Left Shift', 'Ctrl': ':KBX|Ctrl', 'Alt': ':KBR3|Alt', 'Fn': ':KBX|Fn',
    'F1': ':KBR7|F1', 'F2': ':KBR7|F2', 'F3': ':KBR7|F3', 'F4': ':KBR7|F4', 'F5': ':KBR7|F5',
    'F6': ':KBR7|F6', 'F7': ':KBR7|F7', 'F8': ':KBR5|F8', 'F9': ':KBR5|F9', 'F10': ':KBR5|F10',
}
for _port, _letters in ((0, 'DHGSAF'), (1, 'NMBVC'), (2, 'LJKXZ'), (6, 'OIPUEYTWQR')):
    for _letter in _letters:
        KEYS[_letter] = ':KBR%d|%s' % (_port, _letter)
ALIASES = {'Home': 'Fn+Left', 'End': 'Fn+Right', 'PgUp': 'Fn+Up', 'PgDn': 'Fn+Down', 'Hangul': 'Shift+Space'}


def key(names):
    """key('PgDn'), key('Shift+Tab'), key('Hangul')"""
    return 'key ' + '&'.join(KEYS[n] for n in ALIASES.get(names, names).split('+'))


def keys(text):
    """Letters as real keys, for Hangul: keys('gksrmf'). A capital is typed with Shift"""
    return [key('Shift+' + c if c.isupper() else c.upper()) for c in text]


def typed(text):
    return 'type ' + text


def snap(name):
    return 'snap ' + name


def wait(seconds):
    return 'wait %g' % seconds


def settle(quiet=1, timeout=60):
    """Until the screen has not changed for quiet seconds"""
    return 'settle %g %g' % (quiet, timeout)


def loaded(timeout=180):
    """Until the page is complete, not only what is on the screen"""
    return 'loaded %g' % timeout


def status(name):
    """Reads the text of the status bar, returned by boot()"""
    return 'status ' + name


def _ramdisk():
    path = os.path.join(MAME_DIR, 'tools')
    if path not in sys.path:
        sys.path.insert(0, path)
    import ramdisk
    return ramdisk


def ensure_base():
    """A machine that has been through the first setup and was turned off, made again when MAME changes"""
    if not os.path.exists(MAME):
        sys.exit('MAME HP 200LX not found: %s (set HP200LX_MAME)' % MAME)
    want = '%d %d' % (os.path.getsize(MAME), int(os.path.getmtime(MAME)))
    if os.path.exists(STAMP) and open(STAMP).read().strip() == want:
        return
    print('making the base machine state')
    shutil.rmtree(BASE, ignore_errors=True)
    r = subprocess.run([sys.executable, '-I', '-B', '-X', 'utf8', os.path.join(MAME_DIR, 'tools', 'hp200lx_run.py'),
                        'init', BASE, '--owner', 'MicroWeb|Emulator|Test'],
                       capture_output=True, text=True, encoding='utf-8', errors='replace')
    if r.returncode or 'powered off: True' not in r.stdout:
        sys.exit('could not make the base state:\n' + r.stdout + r.stderr)
    with open(STAMP, 'w') as f:
        f.write(want + '\n')


class Result:
    def __init__(self, name, out):
        self.name = name
        self.out = out              # folder with NAME.png of every snap()
        self.problems = []
        self.status = {}            # name: (general message, hover message)
        self.seconds = 0


def boot(name, files, args, steps, keep=False, program=None):
    """Boots C:\\MW\\MICROWEB -video=b ARGS with the files {name on C:\\MW: path from the repository root}.
    steps start once MicroWeb has switched to graphics. Returns a Result"""
    ramdisk = _ramdisk()
    out = os.path.join(OUT, 'run', name)
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    nv = os.path.join(out, 'nv')
    shutil.copytree(os.path.join(BASE, 'nv'), nv)

    img = ramdisk.FatImage(os.path.join(nv, 'hp200lx', 'nvram'))
    contents = dict(PROGRAM)
    contents.update(program or {})
    contents.update(files)
    for dos, host in contents.items():
        img.put(os.path.join(ROOT, host), '\\MW\\' + dos)
    for dos, lines in (('CONFIG.SYS', ['buffers=20', 'files=30', 'lastdrive=J']),
                       ('AUTOEXEC.BAT', ['@echo off', 'path c:\\;d:\\;d:\\bin;d:\\dos', 'c:', 'cd \\MW',
                                         'MICROWEB -video=b ' + args])):
        path = os.path.join(out, dos)
        with open(path, 'wb') as f:
            f.write(('\r\n'.join(lines) + '\r\n').encode('ascii'))
        img.put(path, '\\' + dos)
    img.save()

    plan = ['wait 2', key('Ctrl+Alt+Del'), 'wait 1', 'mode 6 60']
    for step in steps:
        plan += step if isinstance(step, list) else [step]
    steps_path = os.path.join(out, 'steps.txt')
    with open(steps_path, 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(plan) + '\n')

    env = dict(os.environ, LX_OUT=out.replace('\\', '/'), LX_STEPS=steps_path)
    log_path = os.path.join(out, 'mame.log')
    start = time.time()
    result = Result(name, out)
    problems = result.problems
    with open(log_path, 'wb') as log:
        try:
            subprocess.run([MAME, 'hp200lx', '-rompath', os.path.join(MAME_DIR, 'roms'), '-nvram_directory', nv,
                            '-video', 'none', '-sound', 'none', '-nothrottle', '-skip_gameinfo',
                            '-autoboot_script', os.path.join(HERE, 'lx.lua')],
                           cwd=out, env=env, stdout=log, stderr=subprocess.STDOUT, timeout=300)
        except subprocess.TimeoutExpired:
            problems.append('MAME did not finish in 300 s')
    text = open(log_path, encoding='utf-8', errors='replace').read()
    problems.extend(line for line in text.splitlines() if 'PROBLEM' in line or 'LUA ERROR' in line or 'Fatal' in line)
    if ' END' not in text and not problems:
        problems.append('MAME ended before the last step')
    for line in text.splitlines():
        if line.startswith('LXSTATUS '):
            step, general, hover = line[9:].split('|', 2)
            result.status[step] = (general, hover)
    if not keep:
        shutil.rmtree(nv, ignore_errors=True)
    result.seconds = time.time() - start
    return result
