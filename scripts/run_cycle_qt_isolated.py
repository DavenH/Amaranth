#!/usr/bin/env python3
"""Run a focused Qt check on a hidden nested X11 display, leaving the desktop alone."""
import argparse
import ctypes as C
import json
import os
from pathlib import Path
import signal
import subprocess
import time

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--out', type=Path, required=True)
parser.add_argument('command', nargs=argparse.REMAINDER)
args = parser.parse_args()
command = args.command[1:] if args.command[:1] == ['--'] else args.command
if not command:
    parser.error('Pass one focused command after --')
args.out.mkdir(parents=True, exist_ok=False)

xlib = C.CDLL('libX11.so.6')
xlib.XOpenDisplay.argtypes = [C.c_char_p]
xlib.XOpenDisplay.restype = C.c_void_p
xlib.XDefaultRootWindow.argtypes = [C.c_void_p]
xlib.XDefaultRootWindow.restype = C.c_ulong
xlib.XCreateSimpleWindow.argtypes = [C.c_void_p, C.c_ulong, C.c_int, C.c_int,
        C.c_uint, C.c_uint, C.c_uint, C.c_ulong, C.c_ulong]
xlib.XCreateSimpleWindow.restype = C.c_ulong
xlib.XUnmapWindow.argtypes = [C.c_void_p, C.c_ulong]
xlib.XDestroyWindow.argtypes = [C.c_void_p, C.c_ulong]
xlib.XCloseDisplay.argtypes = [C.c_void_p]
xlib.XSync.argtypes = [C.c_void_p, C.c_int]
xlib.XInternAtom.argtypes = [C.c_void_p, C.c_char_p, C.c_int]
xlib.XInternAtom.restype = C.c_ulong

host = xlib.XOpenDisplay(None)
if not host:
    raise SystemExit('An existing X11 host display is required for Xephyr')
window = xlib.XCreateSimpleWindow(host, xlib.XDefaultRootWindow(host), -12000, -12000,
        2240, 1260, 0, 0, 0)
xlib.XSync(host, False)
server = None
child = None
error = None
display = None
map_state = None


def interrupted(signum, _frame):
    raise RuntimeError('Isolated check interrupted by signal ' + str(signum))


def stop(process):
    if process and process.poll() is None:
        process.terminate()
        try:
            process.wait(timeout=3)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait(timeout=3)


signal.signal(signal.SIGTERM, interrupted)
try:
    number = next(number for number in range(98, 120)
            if not Path('/tmp/.X11-unix/X' + str(number)).exists()
            and not Path('/tmp/.X' + str(number) + '-lock').exists())
    display = ':' + str(number)
    with (args.out / 'server.log').open('x') as log:
        server = subprocess.Popen(['Xephyr', display, '-parent', hex(window), '-screen', '2240x1260',
                '-dpi', '96', '-no-host-grab', '-noreset', '-ac', '-nolisten', 'tcp', '+iglx'],
                stdout=log, stderr=subprocess.STDOUT)
    deadline = time.monotonic() + 10
    while True:
        if server.poll() is not None:
            raise RuntimeError('Nested X server exited; inspect server.log')
        probe = xlib.XOpenDisplay(display.encode('ascii'))
        if probe:
            # JUCE queries existing ICCCM/EWMH atoms before creating a peer.
            for name in (b'WM_PROTOCOLS', b'WM_TAKE_FOCUS', b'WM_DELETE_WINDOW',
                    b'_NET_WM_PING', b'WM_CHANGE_STATE', b'WM_STATE',
                    b'_NET_WM_WINDOW_TYPE', b'_NET_WM_STATE', b'_NET_WM_STATE_HIDDEN'):
                xlib.XInternAtom(probe, name, False)
            xlib.XSync(probe, False)
            xlib.XCloseDisplay(probe)
            break
        if time.monotonic() >= deadline:
            raise TimeoutError('Nested X display did not become ready')
        time.sleep(0.05)
    xlib.XUnmapWindow(host, window)
    xlib.XSync(host, False)
    info = subprocess.check_output(['xwininfo', '-id', hex(window)], text=True, timeout=3)
    map_state = next(line.strip() for line in info.splitlines() if 'Map State:' in line)
    if map_state != 'Map State: IsUnMapped':
        raise RuntimeError('The owned host window must stay hidden')
    env = dict(os.environ, DISPLAY=display, LIBGL_ALWAYS_SOFTWARE='1')
    env.pop('XAUTHORITY', None)
    with (args.out / 'command.log').open('x') as log:
        child = subprocess.Popen(command, env=env, stdout=log, stderr=subprocess.STDOUT)
        child.wait(timeout=120)
except (OSError, RuntimeError, TimeoutError, subprocess.SubprocessError, StopIteration) as exc:
    error = str(exc)
finally:
    stop(child)
    stop(server)
    xlib.XDestroyWindow(host, window)
    xlib.XCloseDisplay(host)
    receipt = dict(command=command, exitCode=child.returncode if child else None, error=error,
            display=display, hostWindowMapState=map_state,
            scope='Hidden Xephyr X11 with software GL; input/scene delivery, not hardware rendering or latency proof')
    (args.out / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
if error:
    raise SystemExit(error)
raise SystemExit(child.returncode)
