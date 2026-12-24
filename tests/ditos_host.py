"""Exercise remote inputs with a slow LCD refresh and parse cable telemetry."""
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import Mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from radiomon import battery_sample, sweep_sample, sweep_timing


class RemoteTests(unittest.TestCase):
    def test_sweep(self):
        port = Mock()
        port.readline.side_effect = [b'#event', b'@sweep ms 2000 probes 340 rechecks 20 candidates 1', b'@ok']
        self.assertTrue(sweep_sample(port).startswith('160.0 regular probes/s'))
        port.write.assert_called_once_with(b'!sweep\r\n')
        port.readline.side_effect = [b'@sweep ms 0 probes 0 rechecks 0 candidates 0', b'@ok']
        self.assertIn('Waiting', sweep_sample(port))
        for reply in (b'@err', b'@sweep ms 100 probes 1 rechecks 2 candidates 0'):
            port.readline.side_effect = [reply, b'@ok']
            with self.assertRaises(RuntimeError):
                sweep_sample(port)

    def test_sweep_timing(self):
        port = Mock()
        port.readline.side_effect = [b'@sweeptime ticks 10 scan_ms 154 draw_ms 26 max_tick_ms 31', b'@ok']
        result = sweep_timing(port)
        self.assertIn('scan 15.40 ms/loop', result)
        self.assertIn('display 2.60 ms/loop', result)
        self.assertIn('longest loop 31 ms', result)
        port.write.assert_called_once_with(b'!sweeptime\r\n')
        port.readline.side_effect = [b'@sweeptime ticks 0 scan_ms 0 draw_ms 0 max_tick_ms 0', b'@ok']
        self.assertIn('Waiting', sweep_timing(port))
        port.readline.side_effect = [b'@err']
        with self.assertRaisesRegex(RuntimeError, 'rust11'):
            sweep_timing(port)

    def test_battery(self):
        port = Mock()
        port.readline.side_effect = [b'#event\n', b'@battery 1CE3 55 0\n', b'@ok\n']
        self.assertEqual(battery_sample(port), (7395, 85, 0))
        port.write.assert_called_once_with(b'!battery\r\n')
        for reply in (b'@err', b'@battery 0000 00 0', b'@battery 1CE3 FF 1'):
            port.readline.side_effect = [reply, b'@ok']
            with self.assertRaises(RuntimeError):
                battery_sample(port)

    def test_remote_keys(self):
        app = (ROOT / 'src/app/app.c').read_text()
        start = app.index('#define MON_KEYS')
        queue = app[start:app.index('#endif', start)]
        code = """
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
typedef uint8_t KEY_Code_t;
static uint16_t tick;
#define APP_TICK_MS tick
""" + queue + """
static void check(int step, int held, int gap) {
    tick = step;
    APP_MonKey(7, 70);
    APP_MonKey(7, 70);
    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < held; j++) assert(mon_key(0) == 7);
        for (int j = 0; j < gap; j++) assert(mon_key(0) == 0);
    }
    assert(mon_key(3) == 3);
}
int main(void) {
    check(144, 2, 2);
    check(2, 36, 21);
}
"""
        with tempfile.TemporaryDirectory() as tmp:
            binary = Path(tmp) / 'keys'
            subprocess.run(['cc', '-std=c11', '-x', 'c', '-', '-o', binary],
                           input=code, text=True, check=True)
            subprocess.run([binary], check=True)


if __name__ == '__main__':
    unittest.main()
