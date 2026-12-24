#!/usr/bin/env python3
"""The PC side of the radio's remote-control monitor (src/app/monitor.h; ENABLE_REMOTE or ENABLE_DEBUGGING builds).

One process owns the cable's serial port and logs everything the radio says (build/radiomon.log, with times);
commands come in on a local TCP port, one line each, and the reply ('@' lines up to "@ok" / "@err") goes back.
Unasked '#' lines (events: APRS packets heard, FSK sync words) only go to the log.

    python tools/radiomon.py cpu --port COM7              # direct read-only samples, without serve
    python tools/radiomon.py serve --port COM7            # keep running (in the background)
    python tools/radiomon.py send "state"                 # a command ('!' added); prints the reply
    python tools/radiomon.py send "app stat"
    python tools/radiomon.py log [-n 40]                  # the end of the log

tools/radio_mcp.py offers the same as MCP tools for an AI agent. CHIRP still works on the same cable while this runs
only if this is stopped first (one program per serial port).
"""
import argparse
import os
import queue
import re
import socket
import socketserver
import sys
import threading
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LOG = os.path.join(ROOT, 'build', 'radiomon.log')
HOST, TCP_PORT = '127.0.0.1', 8765


def stamp():
    t = time.time()
    return time.strftime('%H:%M:%S', time.localtime(t)) + '.%03d' % (int(t * 1000) % 1000)


class Radio:
    def __init__(self, port, baud):
        import serial
        self.serial_mod = serial
        self.port, self.baud = port, baud
        self.ser = None
        self.replies = queue.Queue()
        self.lock = threading.Lock()
        self.log = open(LOG, 'a', encoding='utf-8', buffering=1)
        threading.Thread(target=self.reader, daemon=True).start()

    def note(self, text):
        self.log.write('%s %s\n' % (stamp(), text))

    def open(self):
        while True:
            try:
                self.ser = self.serial_mod.serial_for_url(self.port, self.baud, timeout=0.1)
                self.note('--- port %s open' % self.port)
                return
            except (self.serial_mod.SerialException, OSError) as e:
                self.note('--- port error: %s' % e)
                time.sleep(2)

    def reader(self):
        buf = b''
        while True:
            if self.ser is None:
                self.open()
            try:
                b = self.ser.read(256)
            except (self.serial_mod.SerialException, OSError) as e:
                self.note('--- read error: %s' % e)
                self.ser = None
                time.sleep(1)
                continue
            buf += b
            while b'\n' in buf:
                line, buf = buf.split(b'\n', 1)
                text = line.decode('latin-1').rstrip('\r')
                if not text:
                    continue
                self.note(text)
                if text.startswith('@'):
                    self.replies.put(text)

    def command(self, cmd, timeout=4.0):
        cmd = cmd.strip()
        if not cmd.startswith('!'):
            cmd = '!' + cmd
        with self.lock:
            while not self.replies.empty():
                self.replies.get_nowait()
            if self.ser is None:
                return ['@err port not open']
            self.note('> ' + cmd)
            try:
                self.ser.write(b'\r\n' + cmd.encode('latin-1') + b'\r\n')
            except (self.serial_mod.SerialException, OSError) as e:
                return ['@err write: %s' % e]
            out, end = [], time.time() + timeout
            while time.time() < end:
                try:
                    r = self.replies.get(timeout=0.1)
                except queue.Empty:
                    continue
                out.append(r)
                if r == '@ok' or r.startswith('@err'):
                    return out
            out.append('@err no reply in %.0f s (radio not in a debug build, busy, or not on this port)' % timeout)
            return out


def serve(a):
    os.makedirs(os.path.dirname(LOG), exist_ok=True)
    radio = Radio(a.port, a.baud)

    class H(socketserver.StreamRequestHandler):
        def handle(self):
            line = self.rfile.readline().decode('latin-1').strip()
            if not line:
                return
            t = 4.0
            if line.startswith('~'):              # "~SECONDS command": a longer wait (beacon, big dumps)
                t, line = line[1:].split(' ', 1)
                t = float(t)
            self.wfile.write(('\n'.join(radio.command(line, t)) + '\n').encode('latin-1'))

    socketserver.ThreadingTCPServer.allow_reuse_address = True
    with socketserver.ThreadingTCPServer((HOST, TCP_PORT), H) as srv:
        radio.note('--- serving on %s:%d' % (HOST, TCP_PORT))
        srv.serve_forever()


def send(cmd, timeout=4.0):
    with socket.create_connection((HOST, TCP_PORT), timeout=timeout + 3) as s:
        s.sendall(('~%g %s\n' % (timeout, cmd)).encode('latin-1'))
        data = b''
        while True:
            b = s.recv(4096)
            if not b:
                break
            data += b
    return data.decode('latin-1').rstrip('\n')


def tail(n):
    try:
        with open(LOG, encoding='utf-8', errors='replace') as f:
            return ''.join(f.readlines()[-n:]).rstrip('\n')
    except FileNotFoundError:
        return '(no log yet)'


def cpu_sample(port):
    """Request the last completed CPU window. Ignore unrelated event lines."""
    port.write(b'!state\r\n')
    end = time.monotonic() + 3
    row = None
    while time.monotonic() < end:
        line = port.readline().decode('ascii', 'replace').strip()
        if line.startswith('@err'):
            raise RuntimeError(line)
        if line.startswith('@screen '):
            row = line
        if line == '@ok' and row:
            match = re.search(r' up_ms (-?\d+) cpu (100|[1-9]?\d) tick (\d+)$', row)
            if not match:
                raise RuntimeError('No CPU reading in !state. This requires the updated rust05 build.')
            uptime, load, tick = map(int, match.groups())
            screen = row.split(' freq ', 1)[0][8:].removeprefix('APP app ').replace('_', ' ')
            usage = 'warming up' if 0 <= uptime < 1000 else f'{load}%'
            return f'{screen}   CPU {usage}   Tick {tick} ms'
    raise RuntimeError('No complete !state reply from the radio.')


def battery_sample(port):
    """Return millivolts, estimated percent and charging flag from DitOS rust08."""
    port.write(b'!battery\r\n')
    end = time.monotonic() + 3
    sample = None
    while time.monotonic() < end:
        line = port.readline().decode('ascii', 'replace').strip()
        if line.startswith('@err'):
            raise RuntimeError('Battery logging requires DitOS rust08 or newer.')
        match = re.fullmatch(r'@battery ([0-9A-F]{4}) ([0-9A-F]{2}) ([01])', line)
        if match:
            sample = tuple(int(value, 16) for value in match.groups())
        if line == '@ok' and sample is not None:
            if not sample[0] or sample[1] > 100:
                raise RuntimeError('No valid battery reading. Wait for the first ADC sample.')
            return sample
    raise RuntimeError('No complete !battery reply from the radio.')


def sweep_sample(port):
    """Read the current or last session. No key events or writes to settings."""
    port.write(b'!sweep\r\n')
    end = time.monotonic() + 3
    sample = None
    while time.monotonic() < end:
        line = port.readline().decode('ascii', 'replace').strip()
        if line.startswith('@err'):
            raise RuntimeError('Sweep timing requires DitOS rust10 or newer.')
        match = re.fullmatch(r'@sweep ms (\d+) probes (\d+) rechecks (\d+) candidates (\d+)', line)
        if match:
            sample = tuple(map(int, match.groups()))
        if line == '@ok' and sample is not None:
            ms, probes, rechecks, candidates = sample
            if max(rechecks, candidates) > probes:
                raise RuntimeError('Invalid sweep counters.')
            if not ms or not probes:
                return 'Waiting for a Spectrum sweep'
            rate = (probes - rechecks) * 1000 / ms
            return (f'{rate:.1f} regular probes/s   {ms/1000:.2f} s   {probes} total   '
                    f'{rechecks} rechecks   {candidates} candidate peaks')
    raise RuntimeError('No complete !sweep reply from the radio.')


def sweep_timing(port):
    """Read the loop counters for the current or most recent sweep."""
    port.write(b'!sweeptime\r\n')
    end = time.monotonic() + 3
    sample = None
    while time.monotonic() < end:
        line = port.readline().decode('ascii', 'replace').strip()
        if line.startswith('@err'):
            raise RuntimeError('Detailed timing requires DitOS rust11 or newer.')
        match = re.fullmatch(r'@sweeptime ticks (\d+) scan_ms (\d+) draw_ms (\d+) max_tick_ms (\d+)', line)
        if match:
            sample = tuple(map(int, match.groups()))
        if line == '@ok' and sample is not None:
            ticks, scan, draw, longest = sample
            if not ticks:
                return 'Waiting for a Spectrum sweep'
            return (f'{ticks} loops   scan {scan/ticks:.2f} ms/loop   '
                    f'display {draw/ticks:.2f} ms/loop   longest loop {longest} ms')
    raise RuntimeError('No complete !sweeptime reply from the radio.')


def watch_port(name, count, interval, mode, timing=False):
    import serial
    with serial.Serial(baudrate=115200, timeout=0.3, write_timeout=2) as port:
        port.dtr = port.rts = False
        port.port = name
        port.open()
        port.reset_input_buffer()
        i = 0
        started = time.monotonic()
        if mode == 'battery':
            print('elapsed_s,millivolts,estimated_percent,charging', flush=True)
        while True:
            start = time.monotonic()
            if mode == 'battery':
                print(round(start - started, 1), *battery_sample(port), sep=',', flush=True)
            else:
                print(stamp(), sweep_sample(port) if mode == 'sweep' else cpu_sample(port), flush=True)
                if timing:
                    print(sweep_timing(port), flush=True)
            i += 1
            if i == count:
                return
            time.sleep(max(0, start + interval - time.monotonic()))


def main():
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest='what', required=True)
    cpu = sub.add_parser('cpu', help='watch CPU load directly over the programming cable')
    cpu.add_argument('--port', required=True)
    cpu.add_argument('--count', type=int, help='stop after this many samples (default: until Ctrl+C)')
    sweep = sub.add_parser('sweep', help='read current or last Spectrum Scan speed (DitOS rust10+)')
    sweep.add_argument('--port', required=True)
    sweep.add_argument('--timing', action='store_true', help='show scan and display time per loop (rust11+)')
    sweep.add_argument('--count', type=int, default=1, help='samples at one-second intervals')
    battery = sub.add_parser('battery', help='log battery readings to CSV (DitOS rust08+)')
    battery.add_argument('--port', required=True)
    battery.add_argument('--interval', type=int, default=60, help='seconds between samples')
    battery.add_argument('--count', type=int, help='stop after this many samples')
    s = sub.add_parser('serve')
    s.add_argument('--port', default='COM7')
    s.add_argument('--baud', type=int, default=115200)
    c = sub.add_parser('send')
    c.add_argument('cmd')
    c.add_argument('--timeout', type=float, default=4.0)
    lg = sub.add_parser('log')
    lg.add_argument('-n', type=int, default=40)
    a = ap.parse_args()
    if a.what in ('cpu', 'battery', 'sweep'):
        if a.what == 'battery' and a.interval < 1:
            ap.error('--interval must be positive')
        if a.count is not None and a.count < 1:
            ap.error('--count must be positive')
        try:
            watch_port(a.port, a.count, getattr(a, 'interval', 1), a.what, getattr(a, 'timing', False))
        except KeyboardInterrupt:
            pass
        except (OSError, RuntimeError, ImportError) as e:
            print(e, file=sys.stderr)
            return 1
    elif a.what == 'serve':
        serve(a)
    elif a.what == 'send':
        try:
            print(send(a.cmd, a.timeout))
        except OSError as e:
            print('not running? (python tools/radiomon.py serve --port COM7): %s' % e)
            return 1
    else:
        print(tail(a.n))
    return 0


if __name__ == '__main__':
    sys.exit(main())
