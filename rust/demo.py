"""Build a disposable emulator image with four fictional receive-only memories."""
import binascii
from pathlib import Path

channels = [
    ("PINE RIDGE", "14652000"),
    ("NORTH SUMMIT", "46256250"),
    ("AIRFIELD", "11850000"),
    ("", "44600625"),
]

image = bytearray(b"\xff" * 0x200000)
for i, (name, freq) in enumerate(channels):
    record = bytearray(32)
    record[:4] = bytes.fromhex(freq)[::-1]  # little-endian BCD, 10 Hz units
    record[4:8] = b"\xff" * 4              # receive only
    record[15] = 4                         # include in scan
    record[20:32] = name.encode("ascii").ljust(12, b"\0")
    image[i * 32:(i + 1) * 32] = record

# Start A in memory mode and B in VFO mode. Deliberately use FREQ for the
# two-panel preference to catch loss of the name in single-channel mode.
settings = bytearray(96)
settings[0] = 3
settings[5] = 8
settings[0x0D] = 1
settings[0x1A] = 1
settings[0x21] = 10  # MENU EXIT, 60 seconds
# Map the demo's equals key to HEARD, using the firmware's button mapping.
settings[0x40] = 0xA5
settings[0x41] = 8
settings[0x4B] = 23 + 2 + 1
settings[0x5E:] = binascii.crc_hqx(settings[:0x5E], 0).to_bytes(2, 'little')
image[0x9010:0x9070] = settings
Path("build/rust-ui").mkdir(parents=True, exist_ok=True)
Path("build/rust-ui/demo.bin").write_bytes(image)
