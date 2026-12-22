// DitOS band plan v1. Frequencies are unsigned 10 Hz units, little endian.
// Each write replaces one complete plan and is followed by a separate read.
export const presets = [
  ['Airband',118,137], ['2 Meter',144,148], ['Marine',156,162],
  ['VHF',150,174], ['70 cm',420,450], ['GMRS',462,468],
];
export const steps = [5,12.5,25,6.25,10];

export function encodeBands({adaptive, rows}) {
  if (rows.length !== 8) throw new Error('Expected eight bands.');
  const bytes = new Uint8Array(44), view = new DataView(bytes.buffer);
  for (const [i, row] of rows.entries()) {
    if (row.enabled) bytes[42] |= 1 << i;
    if (!steps.includes(row.step)) throw new Error('Choose a valid step.');
    bytes[34 + i] = steps.indexOf(row.step);
    if (i < presets.length) continue;
    const n = i - presets.length;
    const name = row.name.toUpperCase();
    if (!name.trim() || !/^[A-Z0-9 .+/#*()\-]{1,8}$/.test(name))
      throw new Error('Enter a name of up to eight keypad characters.');
    bytes.set(new TextEncoder().encode(name), 16 + n * 9);
    const [lo,hi] = [row.lo,row.hi].map(x => Math.round(x * 100000));
    if (!(lo < hi && ((lo >= 1800000 && hi <= 66000000) || (lo >= 84000000 && hi <= 130000000))))
      throw new Error('Use increasing limits within 18–660 or 840–1300 MHz.');
    view.setUint32(n * 8, lo, true);
    view.setUint32(n * 8 + 4, hi, true);
  }
  if (!bytes[42]) throw new Error('Select at least one band.');
  bytes[43] = adaptive ? 1 : 0;
  return Array.from(bytes, b => b.toString(16).padStart(2, '0')).join('').toUpperCase();
}

export async function readBands(link) {
  const [line] = await link.cmd('bands');
  if (!/^bands [0-9A-F]{88}$/.test(line)) throw new Error('Unexpected band data.');
  const bytes = Uint8Array.from(line.slice(6).match(/../g), h => parseInt(h, 16));
  const view = new DataView(bytes.buffer);
  const rows = Array.from({length: 8}, (_, i) => {
    const n = i - presets.length;
    const [name,lo,hi] = presets[i] || [
      new TextDecoder().decode(bytes.slice(16 + n * 9, 24 + n * 9)).split('\0')[0],
      view.getUint32(n * 8,true) / 100000, view.getUint32(n * 8 + 4,true) / 100000,
    ];
    return {name, lo, hi, enabled: !!(bytes[42] & (1 << i)), step: steps[bytes[34+i]]};
  });
  const plan = {adaptive: !!bytes[43], rows};
  if (encodeBands(plan) !== line.slice(6)) throw new Error('Invalid band data.');
  return plan;
}

export async function saveBands(link, plan) {
  const expected = encodeBands(plan);
  await link.cmd('bands ' + expected, 6000);
  if (encodeBands(await readBands(link)) !== expected) throw new Error('Band settings did not match after saving.');
}
