#!/usr/bin/env python3
"""
Extract embedded WAV samples from Kontakt monolith NKI files,
detect pitch via YIN autocorrelation, and generate SFZ instruments.

Output layout:
  sf2_wav/ARP_ProSoloist/{Sound Name}/note_NNN_Xn.wav
  sf2_sfz/ARP_ProSoloist/{Sound Name}.sfz
"""

import os, struct, wave, numpy as np
from pathlib import Path

# ─── Paths ────────────────────────────────────────────────────────────────────
ROOT   = Path(__file__).parent.parent
NKI_DIR = ROOT / "nki" / "ARP+PRO+SOLOIST+Kontakt+Collection"
WAV_OUT = ROOT / "sf2_wav"  / "ARP_ProSoloist"
SFZ_OUT = ROOT / "sf2_sfz" / "ARP_ProSoloist"

NOTE_NAMES = ['C','Cs','D','Ds','E','F','Fs','G','Gs','A','As','B']
NOTE_DISPLAY = ['C','C#','D','D#','E','F','F#','G','G#','A','A#','B']

def midi_to_name(n):
    return NOTE_NAMES[n % 12] + str(n // 12 - 1)

def midi_to_display(n):
    return NOTE_DISPLAY[n % 12] + str(n // 12 - 1)

# ─── WAV extraction ───────────────────────────────────────────────────────────

def extract_wavs_from_nki(nki_path):
    """Return list of raw WAV bytes embedded in a Kontakt monolith NKI."""
    with open(nki_path, 'rb') as f:
        data = f.read()
    wavs = []
    pos = 0
    while True:
        pos = data.find(b'RIFF', pos)
        if pos < 0:
            break
        if data[pos+8:pos+12] == b'WAVE':
            size = struct.unpack_from('<I', data, pos+4)[0]
            if 1024 < size < 60_000_000:        # 1KB … 60MB sanity range
                wavs.append(data[pos : pos + 4 + size])
        pos += 4
    return wavs

# ─── WAV reading ──────────────────────────────────────────────────────────────

def read_wav_bytes(raw_bytes):
    """Return (samples float32, sample_rate) from raw WAV bytes."""
    import io
    with wave.open(io.BytesIO(raw_bytes)) as w:
        sr = w.getframerate()
        sw = w.getsampwidth()
        nf = w.getnframes()
        raw = w.readframes(nf)
    if sw == 3:
        n = len(raw) // 3
        arr = np.empty(n, dtype=np.float32)
        for i in range(n):
            v = struct.unpack_from('<i', bytes([raw[i*3], raw[i*3+1], raw[i*3+2], 0]))[0] >> 8
            arr[i] = v / 2**23
        return arr, sr
    elif sw == 2:
        return np.frombuffer(raw, dtype=np.int16).astype(np.float32) / 32768, sr
    elif sw == 1:
        return (np.frombuffer(raw, dtype=np.uint8).astype(np.float32) - 128) / 128, sr
    return None, sr

# ─── YIN pitch detection ──────────────────────────────────────────────────────

def yin_pitch(samples, sr, fmin=40, fmax=3000):
    tau_max = int(sr / fmin)
    tau_min = int(sr / fmax)
    if len(samples) < tau_max * 2:
        return None
    # Use a stable middle chunk
    start = min(len(samples) // 5, int(sr * 0.1))
    chunk = samples[start : start + min(tau_max * 2, int(sr * 0.5))].astype(np.float64)
    n     = len(chunk)
    win   = min(tau_max, n // 2)

    d = np.zeros(win)
    for tau in range(1, win):
        diff = chunk[:win] - chunk[tau:tau+win]
        d[tau] = np.dot(diff, diff)

    # Cumulative mean normalised difference
    cmnd = np.ones(win)
    s = 0.0
    for i in range(1, win):
        s += d[i]
        cmnd[i] = d[i] * i / s if s > 0 else 1.0

    threshold = 0.12
    for tau in range(tau_min, win - 1):
        if cmnd[tau] < threshold and cmnd[tau] < cmnd[tau-1] and cmnd[tau] < cmnd[tau+1]:
            return sr / tau   # fundamental freq in Hz

    # Fallback: global minimum
    best = int(np.argmin(cmnd[tau_min:])) + tau_min
    return sr / best if cmnd[best] < 0.4 else None

def freq_to_midi(freq):
    if freq is None or freq <= 0:
        return None
    return round(69 + 12 * np.log2(freq / 440.0))

# ─── Loop-point detection ─────────────────────────────────────────────────────

def find_loop_points(samples, sr):
    """Find loop start/end near 25% and 75% of sample at zero-crossings."""
    n = len(samples)
    if n < sr * 0.5:          # < 500ms → don't loop
        return None, None

    def nearest_zero_crossing(arr, centre, search_range=2048):
        for offset in range(search_range):
            for sign in (+1, -1):
                i = centre + sign * offset
                if 1 <= i < len(arr) - 1:
                    if arr[i] * arr[i-1] <= 0:
                        return i
        return centre

    ls = nearest_zero_crossing(samples, int(n * 0.25))
    le = nearest_zero_crossing(samples, int(n * 0.75))
    if le <= ls:
        return None, None
    return int(ls), int(le)

# ─── SFZ generation ───────────────────────────────────────────────────────────

def generate_sfz(sound_name, note_map, sfz_path):
    """
    note_map: list of (midi_note, wav_filename, loop_start_or_None, loop_end_or_None)
    sorted ascending by midi_note.
    """
    lines = [
        f"// ARP Pro Soloist – {sound_name}",
        f"// {len(note_map)} samples extracted from NKI monolith",
        "<control>",
        f"default_path=../../sf2_wav/ARP_ProSoloist/{sound_name}/",
        "",
        "<global>",
        "ampeg_release=0.6",
        "",
    ]

    for idx, (midi, wav_file, ls, le) in enumerate(note_map):
        # Keyboard zone: from midpoint with previous to midpoint with next
        if idx == 0:
            lokey = 0
        else:
            lokey = (note_map[idx-1][0] + midi) // 2 + 1
        if idx == len(note_map) - 1:
            hikey = 127
        else:
            hikey = (midi + note_map[idx+1][0]) // 2

        parts = [
            f"lokey={lokey}", f"hikey={hikey}",
            f"pitch_keycenter={midi}",
            f"sample={wav_file}",
        ]
        if ls is not None and le is not None:
            parts += [
                "loop_mode=loop_continuous",
                f"loop_start={ls}",
                f"loop_end={le}",
            ]

        lines.append("<region> " + " ".join(parts))

    sfz_path.parent.mkdir(parents=True, exist_ok=True)
    sfz_path.write_text("\n".join(lines) + "\n")

# ─── Main ─────────────────────────────────────────────────────────────────────

def process_nki(nki_path):
    sound_name = nki_path.stem.strip()         # remove trailing spaces in filename
    print(f"\n── {sound_name} ──")

    wav_dir = WAV_OUT / sound_name
    sfz_path = SFZ_OUT / f"{sound_name}.sfz"
    wav_dir.mkdir(parents=True, exist_ok=True)

    # Skip if already done
    if sfz_path.exists() and any(wav_dir.glob("*.wav")):
        print(f"  already processed, skipping")
        return

    print(f"  extracting WAVs from {nki_path.stat().st_size//1_000_000} MB NKI…")
    raw_wavs = extract_wavs_from_nki(nki_path)
    if not raw_wavs:
        print(f"  ⚠ no WAVs found, skipping")
        return
    print(f"  found {len(raw_wavs)} embedded WAVs")

    note_map = []
    for idx, raw in enumerate(raw_wavs):
        samples, sr = read_wav_bytes(raw)
        if samples is None or len(samples) < 100:
            continue

        freq = yin_pitch(samples, sr)
        midi = freq_to_midi(freq)
        if midi is None:
            print(f"  ⚠ sample {idx:03d}: pitch detection failed (freq={freq})")
            midi = 60  # fallback: middle C

        midi = max(0, min(127, midi))
        ls, le = find_loop_points(samples, sr)

        note_name = midi_to_name(midi)
        wav_file  = f"note_{midi:03d}_{note_name}.wav"
        wav_dest  = wav_dir / wav_file

        # Write WAV file (keep original format)
        with open(wav_dest, 'wb') as f:
            f.write(raw)

        note_map.append((midi, wav_file, ls, le))

    if not note_map:
        print("  ⚠ no samples mapped, skipping SFZ")
        return

    # Sort by MIDI note, resolve duplicates by keeping the one with better pitch
    note_map.sort(key=lambda x: x[0])

    # Deduplicate: if two samples have same detected pitch, keep them both
    # but shift duplicates by 1 semitone to avoid overlap
    seen = {}
    deduped = []
    for midi, wav, ls, le in note_map:
        if midi in seen:
            # Try shifting up by 1
            new_midi = midi + 1
            while new_midi in seen and new_midi < 127:
                new_midi += 1
            if new_midi < 127 and new_midi not in seen:
                seen[new_midi] = True
                deduped.append((new_midi, wav, ls, le))
            # else drop the duplicate
        else:
            seen[midi] = True
            deduped.append((midi, wav, ls, le))

    deduped.sort(key=lambda x: x[0])

    generate_sfz(sound_name, deduped, sfz_path)

    # Print range summary
    notes = [midi_to_display(m) for m, *_ in deduped]
    loop_count = sum(1 for _, _, ls, le in deduped if ls is not None)
    print(f"  → {len(deduped)} samples, range {notes[0]}–{notes[-1]}, {loop_count} looped")
    print(f"  SFZ: {sfz_path.relative_to(ROOT)}")


def main():
    nki_files = sorted(NKI_DIR.glob("*.nki"))
    print(f"Found {len(nki_files)} NKI files in {NKI_DIR}")

    WAV_OUT.mkdir(parents=True, exist_ok=True)
    SFZ_OUT.mkdir(parents=True, exist_ok=True)

    for nki in nki_files:
        process_nki(nki)

    # Print summary of generated SFZs
    sfzs = sorted(SFZ_OUT.glob("*.sfz"))
    print(f"\n✓ Generated {len(sfzs)} SFZ files in {SFZ_OUT.relative_to(ROOT)}")
    for s in sfzs:
        print(f"  {s.name}")


if __name__ == "__main__":
    main()
