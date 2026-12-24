"""Count instructions for identical quiet Spectrum sweeps, independent of host speed.

Run from repo root with a demo image. The emulated clock charges each configured
receiver wait but not elapsed CPU or SPI time. Compare work, not seconds on air.
"""
from collections import deque
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
import sys

sys.path.insert(0, str(Path('emu').resolve()))
import boot_chain as boot

fw, isa, tools, demo = sys.argv[1:5]
# Replay a varying noise floor at a fixed input rate. This measures LCD
# traffic at 100 samples/s, not the speed of a physical receiver.
traffic = sys.argv[5:] == ['--traffic']
sym = boot.symbols(str(Path(tools) / 'llvm-nm'), str(Path(fw) / 'firmware.elf'))
events = deque([(3800, '!key MENU 70'), (4300, '!key 3 70'), (4900, '!key 2 70')])
now = 0
probes = []
frames = []
work = []
ticks = []
polls = []
pixels = []
run = boot.E.Machine.run


class Feed:
    def readline(self):
        return (events.popleft()[1] if events and now // 1000 >= events[0][0] else '') + '\n'


def instrument(m, limit):
    if traffic:
        read = m.observe[sym['BK4819_ReadRegister']]

        def noise(c):
            register = c.R[0]
            read(c)
            if register == 0x67 and probes:
                n = len(probes)
                c.R[0] = 56 + ((n * 31) ^ (n // 3)) % 18

        m.observe[sym['BK4819_ReadRegister']] = noise

    keyboard = m.observe[sym['KEYBOARD_Poll']]

    def poll(c):
        polls.append(len(probes))
        keyboard(c)

    def window(c):
        if probes:
            pixels.append((len(probes), c.R[2] * c.R[3]))

    m.observe[sym['KEYBOARD_Poll']] = poll
    m.observe[sym['ST7735S_SetWindow']] = window
    tick = m.observe[sym['APP_Tick']]
    started = False

    def ms(c):
        c.R[0] = now // 1000
        c.pc = c.rets

    def deadline(c):
        global now
        now = max(now, c.R[0] * 1000)
        c.pc = c.rets

    def settle(c):
        global now
        now += c.R[0]
        if traffic and probes:
            now += 6800  # Pad the 3200 us receiver wait to one sample every 10 ms.
        c.pc = c.rets

    def at_tick(c):
        nonlocal started
        tick(c)
        if not started:
            started = True
            m.observe[sym['SYSTEM_Ms']] = ms
            m.observe[sym['SYSTEM_WaitUntil']] = deadline
            m.observe[sym['SYSTEM_WaitUs']] = settle
        if probes:
            ticks.append(c.steps)
        if now > 12000000:
            raise StopIteration

    def probe(c):
        if m.bus.read(sym['band_state'], 1)[0] != 1:
            return
        probes.append((c.R[0], c.R[1]))
        work.append(c.steps)
        if len(probes) == 259:
            raise StopIteration

    def draw(c):
        if probes:
            frames.append((len(probes), c.R[3]))

    m.observe[sym['APP_Tick']] = at_tick
    m.observe[sym['RADIO_ProbeRssi']] = probe
    m.observe[sym['waterfall']] = draw
    run(m, 120000000)


boot.E.Machine.run = instrument
sys.stdin = Feed()
sys.argv = ['boot_chain.py', '--serve', '--lcd', '--dir', fw, '--isa', isa,
            '--tools', tools, '--ext', demo]
log = StringIO()
with redirect_stdout(log):
    boot.main()
assert probes == [(14400000 + 500*i, 3200) for i in range(259)], (len(probes), log.getvalue()[-250:])
assert len(frames) >= 9 and all(stripe == i % 9 for i, (_, stripe) in enumerate(frames)), frames
assert len(ticks) == 129, len(ticks)
assert polls and max(b-a for a, b in zip(polls, polls[1:] + [len(probes)])) <= 2
# Exclude the initial frame. A steady input should not repaint the whole graph.
steady = sum(area for n, area in pixels if n > 20)
if not traffic:
    assert 0 < steady < 123 * 69, steady
print('Varying RSSI:' if traffic else 'Steady RSSI:', steady, 'pixels, at most two probes between key polls')
# Start at the third probe to exclude initial frame setup.
print('256 probes, 3200 us each,', len(frames), 'strips,', work[-1] - work[2], 'emulated instructions')
print('Frame starts at probes', [n for n, stripe in frames if stripe == 0])
