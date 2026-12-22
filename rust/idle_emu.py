"""Check the compiled scheduler with simulated time. Run from the repository root."""
from collections import deque
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
import sys

sys.path.insert(0, str(Path('emu').resolve()))
import boot_chain as boot

image, isa, tools, demo = sys.argv[1:]
sym = boot.symbols(str(Path(tools) / 'llvm-nm'), str(Path(image) / 'firmware.elf'))
# All events go through the emulator's board inputs. KEY 5 presses the physical MENU key.
events = deque([(2500, 'RX 1'), (2850, 'RX 0'), (4800, '!ping'),
                (5600, 'PTT a'), (5626, 'PTT -'), (6000, 'KEY 5'), (7000, '!key 2 70')])
now = 0


class Board:
    def readline(self):
        if events and now >= events[0][0]:
            return events.popleft()[1] + '\n'
        return '\n'


def check(m, limit):
    # boot_chain normally skips waits and advances time on every clock read.
    # Instead advance to each deadline requested by the linked main loop.
    global now
    cpu = m.cpu
    ticks, radio, flash = {}, [], []
    start = sym['APP_Tick']
    wait = sym['SYSTEM_WaitUntil']
    clock = sym['SYSTEM_Ms']
    started = False

    def read_ms(c):
        c.R[0] = now
        c.pc = c.rets

    def value(name, size=1):
        return int.from_bytes(m.bus.read(sym[name], size), 'little')

    while cpu.steps < limit and now < 7800:
        pc = cpu.pc
        if pc == start and not started:
            started = True
            m.observe[clock] = read_ms
        if started:
            if pc == sym['RADIO_Tick']:
                radio.append(now)
            if pc == sym['EXTFLASH_ReadId']:
                flash.append(now)
            if pc == wait:
                # The first deadline uses the boot clock, before our origin.
                interval = cpu.R[0] - now if ticks else 2
                assert 2 <= interval <= 10, (now, interval)
                assert not value('s_ptt_down'), 'short contact passed debounce'
                ticks[now] = (interval, value('s_screen'), value('s_scan_active'), value('s_trx_ms', 4))
                now += interval
        m.step()

    def at(ms):
        return next(v for t, v in ticks.items() if t >= ms)

    def expect(begin, end, step):
        spans = [v[0] for t, v in ticks.items() if begin <= t < end]
        assert spans and set(spans) == {step}, (begin, end, set(spans))

    assert now >= 7800 and not events
    expect(1500, 2500, 10)
    samples = [t for t in radio if 1500 <= t < 3000]
    assert len(samples) == 150 and all(b - a == 10 for a, b in zip(samples, samples[1:])), samples[:8]
    assert len(flash) >= 10 and max(b - a for a, b in zip(flash, flash[1:])) <= 410
    expect(2500, 4200, 2)  # signal, then the Morse decoder's hang time
    assert at(2700)[3] > 0, 'receive audio did not open'
    expect(4500, 4800, 10)
    expect(4800, 4980, 2)  # cable traffic
    expect(5200, 5600, 10)
    expect(5600, 5626, 2)  # raw PTT before debounce
    expect(5800, 6000, 10)
    expect(6000, 6400, 2)  # first raw keypad contact and double-tap window
    expect(6600, 7000, 10)
    assert at(6800)[1] == 1, 'Quick Menu did not open'
    expect(7000, 7800, 2)
    assert at(7700)[2], 'Smart Scan did not start'
    raise Passed


class Passed(SystemExit):
    pass


boot.E.Machine.run = check
sys.stdin = Board()
sys.argv = ['boot_chain.py', '--serve', '--lcd', '--dir', image, '--isa', isa,
            '--tools', tools, '--ext', demo, '--limit', '90000000']
log = StringIO()
try:
    with redirect_stdout(log):
        boot.main()
except Passed:
    assert '@pong' in log.getvalue()
    print('Idle deadlines, radio cadence, flash checks, RX, cable, short PTT, keypad and scan passed.')
else:
    raise SystemExit(log.getvalue().replace(".\n", "")[-450:])
