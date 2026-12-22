#!/usr/bin/env python3
"""Our image in the emulator, with its screen and keypad in a browser.

    python emu/ui_sim.py --isa ../pi32v2-isa --tools <pi32v2-llvm>/bin [--port 8765] [--speed 1] [boot_chain options]

It runs emu/boot_chain.py --serve --lcd (build/fw must have been built) and serves a page on 127.0.0.1 with the
128x128 screen, the radio's keys, PTT-A and PTT-B, and a switch for a received signal. Other options (for example
--calib, --ext FILE) go to boot_chain.py. The keyboard works too: digits, * and #, the arrows for UP and DOWN, Enter for
MENU, Escape or Backspace for EXIT, A for A/B, V for V/M, L for the lamp, = for =, and the space bar held for PTT-A.

The emulated clock is held to the wall clock times --speed (0: as fast as it goes). It is the emulator's count of
SYSTEM_Ms calls, so timing proves nothing about a radio (docs/EMULATOR.md). A key is a short press: KEY holds it
for 60 key reads.
"""
import argparse
import collections
import contextlib
import http.server
import json
import os
import re
import signal
import subprocess
import sys
import threading
import time
import webbrowser

HERE = os.path.dirname(os.path.abspath(__file__))

ASSETS = {'/': ('ui_sim.html', 'text/html'), '/ui_sim.css': ('ui_sim.css', 'text/css'),
          '/ui_sim.js': ('ui_sim.js', 'text/javascript')}


def memories(argv):
    """Read the initial channel names and BCD frequencies from the supplied emulator image."""
    if '--ext' not in argv:
        return []
    with open(argv[argv.index('--ext') + 1], 'rb') as f:
        data = f.read(999 * 32)
    result = []
    for offset in range(0, len(data) - 31, 32):
        row = data[offset:offset + 32]
        digits = row[:4][::-1].hex()
        if digits.isdecimal() and int(digits):
            name = row[20:].split(b'\xff')[0].split(b'\0')[0].decode('ascii', 'replace').strip()
            result.append(dict(id=offset // 32 + 1, name=name, freq=int(digits)))
    return result


def valid_command(line):
    # Leave firmware monitor commands alone. Validate operands parsed by the Python emulator.
    patterns = {
        'KEY': r'[0-9]+', 'KEYLATER': r'[0-9]+', 'SWITCH': r'[0-9]+',
        'PTT': r'(?:a|b|ab|-)(?: +[0-9]+)?', 'RX': r'[0-9]+(?: +[0-9]+(?: +(?:voice|static))?)?',
        'BATT': r'[0-9]+(?: +[0-9]+ +[0-9]+)?', 'DTMF': r'[0-9ABCD*#]+',
        'UART': r'(?:[0-9a-fA-F]{2} *)+', 'FSK': r'(?:[0-9a-fA-F]{2} *)+',
    }
    command, _, args = line.partition(' ')
    return command not in patterns or re.fullmatch(patterns[command], args.strip()) is not None


class Emu:
    """boot_chain.py --serve --lcd as a child: each '.' it prints wants a line, which is a queued command, LCD for
    a new picture, or an empty line to let it run."""

    def __init__(self, argv, speed):
        self.cmds = collections.deque()
        self.radio = {}
        self.generation = time.monotonic_ns() // 1000
        self.frame, self.frame_id, self.ms = bytes(128 * 128 * 2), 0, 0
        self.log, self.lock = collections.deque(maxlen=200), threading.Lock()
        self.log_count = 0
        self.speed = speed
        self.proc = subprocess.Popen([sys.executable, os.path.join(HERE, 'boot_chain.py'), '--serve', '--lcd', '--ui-state'] + argv,
                                     stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1,
                                     encoding='latin1')
        self.worker = threading.Thread(target=self.run, daemon=True)
        self.worker.start()

    def close(self):
        self.proc.kill()
        self.proc.wait()
        self.worker.join()
        # A command can still be buffered if the child stopped during a redraw.
        with contextlib.suppress(BrokenPipeError):
            self.proc.stdin.close()
        self.proc.stdout.close()

    def send(self, line):
        self.cmds.append(line.replace('\n', ' ').strip())

    def run(self):
        p, last_lcd, t0 = self.proc, 0.0, None
        for line in p.stdout:
            if line == '.\n':
                now = time.monotonic()
                if self.cmds:
                    out = self.cmds.popleft()
                elif now - last_lcd > 0.04:
                    out, last_lcd = 'LCD', now
                else:
                    out = ''
                try:
                    p.stdin.write(out + '\n')
                    p.stdin.flush()
                except (BrokenPipeError, OSError):
                    break
            elif line.startswith('#ui '):
                self.radio = json.loads(line[4:])
            elif line.startswith('#lcd '):
                _, ms, data = line.split(' ', 2)
                self.ms = int(ms)
                if data.strip() != 'same':
                    self.frame = bytes.fromhex(data.strip())
                    self.frame_id += 1
                if self.speed > 0:               # hold the emulated clock to the wall clock
                    now = time.monotonic()
                    if t0 is None:
                        t0 = now - self.ms / 1000 / self.speed
                    ahead = self.ms / 1000 / self.speed - (now - t0)
                    if ahead > 0:
                        time.sleep(min(ahead, 0.5))
                    elif ahead < -1:                 # slower than real time: don't race to catch up later
                        t0 = now - self.ms / 1000 / self.speed
            else:
                with self.lock:
                    self.log.append(line.rstrip('\n'))
                    self.log_count += 1
        with self.lock:
            self.log.append('(the emulator stopped, code %s)' % p.wait())
            self.log_count += 1


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--port', type=int, default=8765)
    ap.add_argument('--speed', type=float, default=1.0, help='emulated seconds per second; 0 for as fast as it goes')
    ap.add_argument('--no-open', action='store_true', help='do not open the browser')
    a, rest = ap.parse_known_args()
    channels = memories(rest)
    restart_lock = threading.Lock()
    emu = Emu(rest, a.speed)

    class Handler(http.server.BaseHTTPRequestHandler):
        def log_message(self, *args):
            pass

        def reply(self, body, kind):
            self.send_response(200)
            self.send_header('Content-Type', kind)
            self.send_header('Cache-Control', 'no-store')
            self.send_header('Content-Length', str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def local(self):
            """Only the page itself, from this machine: a web page open in the browser must not reach the emulator
            (the serve line has EXT <file>, which writes a file), and a name that rebinds to 127.0.0.1 must not either."""
            ok = ('127.0.0.1:%d' % a.port, 'localhost:%d' % a.port)
            origin = self.headers.get('Origin')
            if self.headers.get('Host') not in ok or (origin is not None and origin not in ('http://' + h for h in ok)):
                self.send_error(403)
                return False
            return True

        def do_GET(self):
            if not self.local():
                return
            path, _, query = self.path.partition('?')
            if path in ASSETS:
                filename, mime = ASSETS[path]
                with open(os.path.join(HERE, filename), 'rb') as f:
                    self.reply(f.read(), mime + '; charset=utf-8')
            elif path == '/channels':
                self.reply(json.dumps(channels).encode(), 'application/json')
            elif path == '/frame':
                self.reply(emu.frame, 'application/octet-stream')
            elif path == '/state':
                try:
                    at = int(query.split('=')[1]) if query.startswith('log=') else 0
                except ValueError:
                    at = 0
                current = emu
                with current.lock:
                    n = current.log_count
                    log = list(current.log)[max(0, at - n + len(current.log)):] if at != n else []
                self.reply(json.dumps({'frame': current.frame_id, 'ms': current.ms, 'log': log, 'logAt': n,
                                       'radio': current.radio, 'generation': current.generation,
                                       'running': current.proc.poll() is None}).encode(), 'application/json')
            else:
                self.send_error(404)

        def do_POST(self):
            if not self.local():
                return
            nonlocal emu
            if self.path == '/restart':
                with restart_lock:
                    emu.close()
                    emu = Emu(rest, a.speed)
                self.reply(b'ok', 'text/plain')
            elif self.path == '/cmd':
                n = int(self.headers.get('Content-Length', 0))
                line = self.rfile.read(min(n, 4096)).decode('latin1')
                if '\r' in line or '\n' in line or line.lstrip().upper().startswith('EXT'):      # writes a file: from boot_chain's own stdin only
                    self.send_error(403)
                    return
                if not valid_command(line.strip()):
                    self.send_error(400)
                    return
                emu.send(line)
                self.reply(b'ok', 'text/plain')
            else:
                self.send_error(404)

    signal.signal(signal.SIGTERM, lambda *_: (_ for _ in ()).throw(KeyboardInterrupt))
    srv = http.server.ThreadingHTTPServer(('127.0.0.1', a.port), Handler)
    url = 'http://127.0.0.1:%d/' % a.port
    print('the emulator page: ' + url, flush=True)
    if not a.no_open:
        webbrowser.open(url)
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        emu.close()


if __name__ == '__main__':
    main()
