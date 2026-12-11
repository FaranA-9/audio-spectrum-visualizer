from pathlib import Path
import csv
import re
import numpy as np

ROOT = Path(__file__).resolve().parent
SPICE = ROOT.parent / '02_LTspice'
FREQ = np.geomspace(10, 100000, 801)


def scalar(value):
    m = re.fullmatch(r'([.\dEe+-]+)([kunp]?)', value)
    return float(m[1]) * {'': 1, 'k': 1e3, 'u': 1e-6, 'n': 1e-9, 'p': 1e-12}[m[2]]


def read_circuit(filename):
    parts = []
    for line in (SPICE / filename).read_text().splitlines()[1:]:
        fields = line.split()
        if not fields or fields[0][0] not in 'RCVX':
            continue
        n = 5 if fields[0][0] == 'X' else 2
        parts.append((fields[0], fields[1:1+n], ' '.join(fields[1+n:])))
    return parts


def solve(parts, frequency):
    nodes = sorted({node for _, ns, _ in parts for node in ns} - {'0'})
    ix = {name: i for i, name in enumerate(nodes)}
    n = len(nodes)
    sources = [p for p in parts if p[0][0] in 'VX']
    a = np.zeros((n + len(sources), n + len(sources)), dtype=complex)
    b = np.zeros(n + len(sources), dtype=complex)

    def stamp(i, j, value):
        if i != '0' and j != '0':
            a[ix[i], ix[j]] += value

    for name, ns, value in parts:
        if name[0] not in 'RC':
            continue
        i, j = ns
        y = 1 / scalar(value) if name[0] == 'R' else 2j * np.pi * frequency * scalar(value)
        for u, v, g in [(i, i, y), (j, j, y), (i, j, -y), (j, i, -y)]:
            stamp(u, v, g)
    for k, (name, ns, value) in enumerate(sources, n):
        if name[0] == 'V':
            i, j = ns
            gain = None
            b[k] = 1 if 'AC 1' in value else 0
        else:
            p, m, vp, j, i = ns
            gain = 100000 / (1 + 1j * frequency / 12)
        for node, sign in [(i, 1), (j, -1)]:
            if node != '0':
                a[ix[node], k] += sign
                a[k, ix[node]] += sign
        if gain is not None:
            if p != '0':
                a[k, ix[p]] -= gain
            if m != '0':
                a[k, ix[m]] += gain
    v = np.linalg.solve(a, b)
    return {name: v[i] for name, i in ix.items()}


def write_csv(filename, names, values):
    with (ROOT / filename).open('w', newline='') as f:
        w = csv.writer(f)
        w.writerow(['Frequency_Hz'] + [n + '_' + q for n in names for q in ('Real', 'Imag')])
        for frequency, row in zip(FREQ, values):
            w.writerow([frequency] + [v for z in row for v in (z.real, z.imag)])


if __name__ == '__main__':
    isolated = [('03_Bass_LPF.cir', 'BASS_OUT'), ('04_Midrange_BPF.cir', 'MID_OUT'),
                ('05_Treble_HPF.cir', 'TREBLE_OUT'), ('02_Audio_Input.cir', 'AUDIO_IN')]
    circuits = [(read_circuit(file), out) for file, out in isolated]
    vals = [[solve(c, f)[out] for c, out in circuits] for f in FREQ]
    write_csv('linear_model_ac.csv', ['Bass', 'Mid', 'Treble', 'Audio'], vals)
    c = read_circuit('07_Integrated_Filter_Bank.cir')
    names = ['AUDIO_IN', 'BASS_OUT', 'MID_OUT', 'TREBLE_OUT', 'GPIO1', 'GPIO2', 'GPIO4']
    vals = [[result[n] for n in names] for result in (solve(c, f) for f in FREQ)]
    write_csv('integrated_linear_model_ac.csv', names, vals)
    print('Wrote isolated and integrated linear-model AC responses.')
