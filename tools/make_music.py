#!/usr/bin/env python3
"""ANetPRISM soundtrack: three original pieces, written as notation here and
turned into Standard MIDI Files (format 1) embedded in src/music_data.c.

    python3 tools/make_music.py          (rewrites src/music_data.c)
    python3 tools/make_music.py --mid D  (also writes the .mid files to D, to listen)

Notation: "D5/2" = note D octave 5 for 2 eighths; "r/2" a rest; chords are
lists. Octave 4 starts at middle C (MIDI 60)."""
import sys, os

PPQ = 96
EIGHTH = PPQ // 2
NOTES = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}


def pitch(n):
    base = NOTES[n[0]]
    i = 1
    while n[i] in '#b':
        base += 1 if n[i] == '#' else -1
        i += 1
    return 12 * (int(n[i:]) + 1) + base


def parse(seq):
    """'D5/2 E5/1 r/1 [D4,F#4,A4]/8' -> [(pitches, eighths)]"""
    out = []
    for tok in seq.split():
        what, dur = tok.split('/')
        if what == 'r':
            out.append(([], float(dur)))
        elif what.startswith('['):
            out.append(([pitch(p) for p in what[1:-1].split(',')], float(dur)))
        else:
            out.append(([pitch(what)], float(dur)))
    return out


def vlq(v):
    b = [v & 0x7F]
    v >>= 7
    while v:
        b.insert(0, (v & 0x7F) | 0x80)
        v >>= 7
    return bytes(b)


def track(events):
    """events: (tick, priority, bytes) -> MTrk chunk"""
    events.sort(key=lambda e: (e[0], e[1]))
    data, now = b'', 0
    for t, _, ev in events:
        data += vlq(t - now) + ev
        now = t
    data += vlq(0) + b'\xff\x2f\x00'
    return b'MTrk' + len(data).to_bytes(4, 'big') + data


def voice(seq, ch, program, vel, gate=0.9, repeat=1):
    ev = [(0, 0, bytes([0xC0 | ch, program]))]
    t = 0
    for _ in range(repeat):
        for ps, d in parse(seq):
            length = int(d * EIGHTH)
            for p in ps:
                ev.append((t, 2, bytes([0x90 | ch, p, vel])))
                ev.append((t + max(1, int(length * gate)), 1, bytes([0x80 | ch, p, 0])))
            t += length
    return ev, t


def drums(pattern, bars, vel=90):
    """pattern: {note: 'x...x...'} one char per sixteenth, 16 per bar"""
    ev, s = [], PPQ // 4
    for bar in range(bars):
        for note, pat in pattern.items():
            for i, c in enumerate(pat):
                if c in 'xX':
                    t = (bar * 16 + i) * s
                    v = vel if c == 'x' else min(127, vel + 25)
                    ev.append((t, 2, bytes([0x99, note, v])))
                    ev.append((t + s // 2, 1, bytes([0x89, note, 0])))
    return ev


def song(bpm, parts, length):
    tempo = int(60_000_000 / bpm)
    head = [(0, 0, b'\xff\x51\x03' + tempo.to_bytes(3, 'big')), (0, 0, b'\xff\x58\x04\x04\x02\x18\x08')]
    chunks = [track(head)] + [track(p) for p in parts]
    # a silent marker at the very end so every loop is exactly `length` long
    chunks.append(track([(length, 0, b'\xff\x06\x03end')]))
    data = b'MThd' + (6).to_bytes(4, 'big') + (1).to_bytes(2, 'big') + len(chunks).to_bytes(2, 'big') + PPQ.to_bytes(2, 'big') + b''.join(chunks)
    # the loop's length in ms, for queueing the next copy before this one ends
    return data, round(length / PPQ * tempo / 1000)


def arps(chords, pattern):
    """each chord (list of note names) spread as eighths by index pattern"""
    out = []
    for ch in chords:
        for i in pattern:
            out.append(ch[i] + '/1')
    return ' '.join(out)


# ---------------------------------------------------------------- title
# "Refraction" -- D major, 92 bpm, 16 bars.  Celesta melody over harp
# arpeggios, a string pad and a soft bass.
T_CHORDS = [['D3', 'A3', 'D4', 'F#4', 'A4'], ['B2', 'F#3', 'B3', 'D4', 'F#4'], ['G2', 'D3', 'G3', 'B3', 'D4'], ['A2', 'E3', 'A3', 'C#4', 'E4'],
            ['D3', 'A3', 'D4', 'F#4', 'A4'], ['F#2', 'C#3', 'F#3', 'A3', 'C#4'], ['G2', 'D3', 'G3', 'B3', 'D4'], ['A2', 'E3', 'A3', 'C#4', 'G4'],
            ['B2', 'F#3', 'B3', 'D4', 'F#4'], ['G2', 'D3', 'G3', 'B3', 'D4'], ['D3', 'A3', 'D4', 'F#4', 'A4'], ['A2', 'E3', 'A3', 'C#4', 'E4'],
            ['G2', 'D3', 'G3', 'B3', 'D4'], ['E3', 'B3', 'E4', 'G4', 'B4'], ['A2', 'E3', 'A3', 'C#4', 'E4'], ['D3', 'A3', 'D4', 'F#4', 'A4']]
T_MELODY = ('r/2 F#5/2 A5/2 D6/2 '      'C#6/3 B5/1 A5/4 '
            'r/2 G5/2 B5/2 D6/2 '        'E6/3 D6/1 C#6/2 A5/2 '
            'F#5/2 A5/2 D6/3 E6/1 '      'F#6/4 E6/2 C#6/2 '
            'D6/2 B5/2 G5/2 B5/2 '       'A5/6 r/2 '
            'B5/2 D6/2 F#6/3 E6/1 '      'D6/2 B5/2 G5/4 '
            'A5/2 F#5/2 D5/2 F#5/2 '     'E5/4 C#5/2 E5/2 '
            'D5/1 E5/1 G5/2 B5/2 D6/2 '  'G6/3 F#6/1 E6/4 '
            'E6/2 C#6/2 A5/2 G5/2 '      'F#5/8')
T_PAD = ' '.join('[%s]/8' % ','.join(c[1:4]) for c in T_CHORDS)
T_BASS = ' '.join('%s/4 %s/4' % (c[0], c[0]) for c in T_CHORDS)


def title():
    arp = arps(T_CHORDS, [0, 2, 3, 4, 3, 2, 1, 2])
    parts = [voice(T_MELODY, 0, 8, 92)[0], voice(arp, 1, 46, 62, 0.95)[0],
             voice(T_PAD, 2, 48, 44, 1.0)[0], voice(T_BASS, 3, 32, 70, 0.8)[0]]
    return song(92, parts, 16 * 8 * EIGHTH)


# ---------------------------------------------------------------- battle
# "Shardstorm" -- A minor, 132 bpm, 16 bars.  Synth bass in eighths, a
# square lead, brass stabs, drums.
B_ROOTS = ['A2', 'F2', 'G2', 'E2', 'A2', 'F2', 'D2', 'E2'] * 2
B_BASS = ' '.join(' '.join('%s/1' % (r if i % 4 != 3 else r[0] + str(int(r[-1]) + 1)) for i in range(8)) for r in B_ROOTS)
B_LEAD = ('A4/2 C5/1 E5/1 A5/2 G5/1 E5/1 '   'F5/3 E5/1 C5/2 A4/2 '
          'G4/2 B4/1 D5/1 G5/2 F5/1 D5/1 '   'E5/4 G#4/2 B4/2 '
          'A4/1 B4/1 C5/1 E5/1 A5/2 C6/2 '   'B5/2 A5/1 F5/1 C5/4 '
          'D5/2 F5/2 A5/2 D6/2 '             'B5/4 G#5/2 E5/2 '
          'E5/2 A5/1 B5/1 C6/2 B5/1 A5/1 '   'C6/3 A5/1 F5/4 '
          'D6/2 B5/1 G5/1 D5/2 G5/2 '        'E5/1 F5/1 G#5/2 B5/4 '
          'C6/2 B5/1 A5/1 E5/2 A5/2 '        'F5/2 A5/2 C6/4 '
          'D6/3 C6/1 A5/2 F5/2 '             'E5/2 G#5/2 B5/1 C6/1 B5/2')
B_STABS = ' '.join('r/2 [%s]/1 r/1 r/2 [%s]/2' % (c, c) for c in
                   ['A3,C4,E4', 'F3,A3,C4', 'G3,B3,D4', 'E3,G#3,B3', 'A3,C4,E4', 'F3,A3,C4', 'D3,F3,A3', 'E3,G#3,B3'] * 2)


def battle():
    beat = {36: 'x.......x.x.....', 38: '....x.......X...', 42: 'x.x.x.x.x.x.x.xx'}
    parts = [voice(B_LEAD, 0, 80, 84, 0.85)[0], voice(B_BASS, 1, 38, 96, 0.7)[0],
             voice(B_STABS, 2, 61, 70, 0.6)[0], drums(beat, 16, 84)]
    return song(132, parts, 16 * 8 * EIGHTH)


# ---------------------------------------------------------------- boss
# "The Hueless Throne" -- D minor, 120 bpm, 16 bars.  Church organ chords,
# a choir line, timpani and a driving low string ostinato.
O_CHORDS = ['D3,F3,A3,D4', 'A#2,D3,F3,A#3', 'C3,E3,G3,C4', 'A2,C#3,E3,A3',
            'D3,F3,A3,D4', 'G2,A#2,D3,G3', 'A2,C#3,E3,A3', 'A2,C#3,E3,G3'] * 2
O_ORGAN = ' '.join('[%s]/6 [%s]/2' % (c, c) for c in O_CHORDS)
O_OSTI = ' '.join(' '.join(['%s/1' % r, '%s/1' % r, '%s/1' % (r[0:-1] + str(int(r[-1]) + 1)), '%s/1' % r] * 2)
                  for r in ['D2', 'A#1', 'C2', 'A1', 'D2', 'G1', 'A1', 'A1'] * 2)
O_CHOIR = ('D5/4 F5/4 '  'F5/4 D5/4 '  'E5/4 G5/4 '  'C#5/8 '
           'A5/4 G5/2 F5/2 ' 'G5/4 A#5/4 ' 'A5/6 G5/2 ' 'E5/8 '
           'D5/2 E5/2 F5/2 A5/2 ' 'A#5/4 A5/4 ' 'G5/2 E5/2 C5/4 ' 'C#5/4 E5/4 '
           'F5/2 A5/2 D6/4 ' 'D6/2 C6/2 A#5/4 ' 'A5/4 C#6/4 ' 'D6/8')


def boss():
    beat = {47: 'x.......x.......', 41: '........x...x...', 49: 'x...............'}
    parts = [voice(O_ORGAN, 0, 19, 70, 0.95)[0], voice(O_CHOIR, 1, 52, 80, 0.95)[0],
             voice(O_OSTI, 2, 48, 90, 0.6)[0], drums(beat, 16, 90)]
    return song(120, parts, 16 * 8 * EIGHTH)


def main():
    songs = [('MUSIC_TITLE', 'aprism-title1.mid', title()), ('MUSIC_BATTLE', 'aprism-battle1.mid', battle()),
             ('MUSIC_BOSS', 'aprism-boss1.mid', boss())]
    here = os.path.dirname(os.path.abspath(__file__))
    out = ['/* Generated by tools/make_music.py -- do not edit.  Original compositions',
           ' * for ANetPRISM (Standard MIDI Files, format 1). */', '#include "music.h"', '']
    songs = [(sym, name, data, ms) for sym, name, (data, ms) in songs]
    for sym, name, data, ms in songs:
        out.append('static const unsigned char %s[%d] = {' % (sym, len(data)))
        for i in range(0, len(data), 16):
            out.append('    ' + ','.join('0x%02x' % b for b in data[i:i + 16]) + ',')
        out.append('};')
    out.append('')
    out.append('static const MusicTrack TRACKS[] = {')
    for sym, name, data, ms in songs:
        out.append('    { "%s", %s, sizeof %s, %d },' % (name, sym, sym, ms))
    out.append('};')
    out.append('')
    out.append('const MusicTrack *music_track(int track)')
    out.append('{')
    out.append('    if (track < 1 || track > (int)(sizeof TRACKS / sizeof TRACKS[0])) return 0;')
    out.append('    return &TRACKS[track - 1];')
    out.append('}')
    with open(os.path.join(here, '..', 'src', 'music_data.c'), 'w') as f:
        f.write('\n'.join(out) + '\n')
    if '--mid' in sys.argv:
        d = sys.argv[sys.argv.index('--mid') + 1]
        os.makedirs(d, exist_ok=True)
        for sym, name, data, ms in songs:
            open(os.path.join(d, name), 'wb').write(data)
    for sym, name, data, ms in songs:
        print(name, len(data), 'bytes', ms, 'ms')


if __name__ == '__main__':
    main()
