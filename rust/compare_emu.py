"""Compare NRFB builds using the same DitOS emulator and demo memories.

Run once per build from the DitOS root. See docs/RE-NOTES.md for build commands.
The clock models scheduler deadlines and receiver waits, not CPU or LCD latency.
"""
from collections import deque
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path('emu').resolve()))
import boot_chain as boot

if len(sys.argv) != 2 or not __debug__:
    raise SystemExit('Usage: python3 -B rust/compare_emu.py BUILD_DIR (assertions required)')
build = Path(sys.argv[1]).resolve()
tools = Path('build/rust-tools/pi32v2-llvm/bin')
sym = boot.symbols(str(tools / 'llvm-nm'), str(build / 'firmware-nrfb.elf'))
events = deque([(3200, 'RX 1'), (5200, 'RX 0'), (7000, '!key # 950')])
now_us = 0
ticks, radio, probes = {}, [], []
run = boot.E.Machine.run


class Feed:
    def readline(self):
        if events and now_us // 1000 >= events[0][0]:
            return events.popleft()[1] + '\n'
        return '\n'


class Complete(SystemExit):
    pass


def instrument(m, limit):
    def value(name, size=1):
        return int.from_bytes(m.bus.read(sym[name], size), 'little')

    def clock(c):
        c.R[0] = now_us // 1000
        c.pc = c.rets

    def deadline(c):
        global now_us
        # The first request still uses the boot clock. Start at the normal 2 ms tick.
        now_us = 2000 if len(ticks) == 1 else max(now_us, c.R[0] * 1000)
        c.pc = c.rets

    def settle(c):
        global now_us
        now_us += c.R[0]
        c.pc = c.rets

    def probe(c):
        if 's_smart_scan' in sym and value('s_smart_scan'):
            raise RuntimeError('Expected regular memory scan')
        probes.append((now_us, c.steps, c.R[0], c.R[1]))
        if len(probes) == 561:
            raise Complete

    boot_tick = m.observe[sym['APP_Tick']]

    def tick(c):
        boot_tick(c)
        if not ticks:
            m.observe[sym['SYSTEM_Ms']] = clock
            m.observe[sym['SYSTEM_WaitUntil']] = deadline
            m.observe[sym['SYSTEM_WaitUs']] = settle
            m.observe[sym['RADIO_ProbeRssi']] = probe
        ms = now_us // 1000
        if ms > 11000 or ms in ticks:
            raise RuntimeError('Unexpected scheduler or missing scan')
        home = (value('s_screen') == 0 and value('s_one') and value('s_mr')
                and not value('gSystemRest') and value('gVfo', 4) == 14652000)
        ticks[ms] = c.steps, home, bool(value('s_trx_ms', 4))

    m.observe[sym['APP_Tick']] = tick
    m.observe[sym['RADIO_Tick']] = lambda c: radio.append(now_us // 1000)
    run(m, limit)


with TemporaryDirectory() as tmp:
    # boot_chain expects generic filenames. Use NRFB for all three artifacts.
    root = Path(tmp)
    (root / 'core').mkdir()
    for name in ('firmware.bin', 'firmware.elf', 'core/core.elf'):
        dst = root / name
        dst.symlink_to(build / Path(name).with_name(dst.stem + '-nrfb' + dst.suffix))
    image = bytearray(Path('build/rust-ui/demo.bin').read_bytes())
    image[0xA919:0xA91B] = b'\x01V'  # MODE_REC + 25, single view on both builds
    (root / 'demo.bin').write_bytes(image)

    boot.E.Machine.run = instrument
    sys.stdin = Feed()
    sys.argv = ['boot_chain.py', '--serve', '--lcd', '--dir', tmp, '--tools', str(tools),
                '--isa', 'build/rust-tools/pi32v2-isa', '--ext', str(root / 'demo.bin')]
    log = StringIO()
    try:
        with redirect_stdout(log):
            boot.main()
    except Complete:
        pass
    else:
        raise SystemExit(log.getvalue().replace('.\n', '')[-500:])


for label, start, receiving in [('Waiting for a signal', 2002, False),
                                ('Receiving a transmission', 4002, True)]:
    end = start + 1000
    assert [t for t in radio if start <= t < end] == list(range(start, end, 10))
    window = [t for t in ticks if start <= t < end]
    assert all(ticks[t][1:] == (True, receiving) for t in window)
    print(label, ticks[end][0] - ticks[start][0], 'instructions,', len(window), 'ticks')

# Skip the held key and initial scan activity. Count 100 complete four-channel passes.
grid = [46256250, 11850000, 44600625, 14652000]
assert all((freq, wait) == (grid[i % 4], 3200) for i, (_, _, freq, wait) in enumerate(probes))
assert probes[160][0] > 7950000 and probes[560][0] - probes[160][0] == 400 * 3200
print('Scanning saved channels', probes[560][1] - probes[160][1], 'instructions, 400 checks')
