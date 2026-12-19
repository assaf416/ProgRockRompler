#!/usr/bin/env python3
"""
Generate Decent Sampler .dspreset files from the existing ARP Pro Soloist SFZ files.

Output: ds_presets/ARP_ProSoloist/{Sound Name}.dspreset
Samples: referenced via relative path to the existing sf2_wav/ folder so no data
         is duplicated.  The presets can also be installed to:
         ~/Documents/Decent Sampler/Presets/ARP Pro Soloist/
         (copy both the .dspreset files AND the matching sf2_wav sub-folders)
"""

import re, os
from pathlib import Path

ROOT    = Path(__file__).parent.parent
SFZ_DIR = ROOT / "sf2_sfz" / "ARP_ProSoloist"
DS_DIR  = ROOT / "ds_presets" / "ARP_ProSoloist"

# ─── Parse SFZ ────────────────────────────────────────────────────────────────

def parse_sfz(sfz_path):
    """
    Returns list of dicts: {loNote, hiNote, rootNote, sample,
                             loopEnabled, loopStart, loopEnd}
    """
    regions = []
    for line in sfz_path.read_text().splitlines():
        line = line.strip()
        if not line.startswith("<region>"):
            continue
        def val(key):
            m = re.search(rf'\b{key}=(\S+)', line)
            return m.group(1) if m else None

        lokey  = val("lokey");  hikey  = val("hikey")
        root   = val("pitch_keycenter"); sample = val("sample")
        ls     = val("loop_start"); le = val("loop_end")
        loop   = val("loop_mode")

        if None in (lokey, hikey, root, sample):
            continue

        regions.append({
            "loNote":      int(lokey),
            "hiNote":      int(hikey),
            "rootNote":    int(root),
            "sample":      sample,
            "loopEnabled": "1" if (loop and loop == "loop_continuous") else "0",
            "loopStart":   int(ls) if ls else 0,
            "loopEnd":     int(le) if le else 0,
        })
    return regions


# ─── Generate .dspreset ──────────────────────────────────────────────────────

DS_UI_WIDTH  = 812
DS_UI_HEIGHT = 375

def make_dspreset(sound_name, regions, wav_subdir):
    """
    wav_subdir: path RELATIVE to the .dspreset file that leads to the WAV folder
                e.g. "../../sf2_wav/ARP_ProSoloist/ARP Banjo"
    """
    sample_lines = []
    for r in regions:
        loop_attrs = ""
        if r["loopEnabled"] == "1":
            loop_attrs = (
                f' loopEnabled="1"'
                f' loopStart="{r["loopStart"]}"'
                f' loopEnd="{r["loopEnd"]}"'
                f' loopCrossfade="512"'
            )
        # Decent Sampler path uses forward slashes and must be XML-encoded
        path = f'{wav_subdir}/{r["sample"]}'.replace("&", "&amp;")
        sample_lines.append(
            f'      <sample path="{path}"'
            f' rootNote="{r["rootNote"]}"'
            f' loNote="{r["loNote"]}"'
            f' hiNote="{r["hiNote"]}"'
            f' volume="1.0"'
            f'{loop_attrs}/>'
        )

    samples_xml = "\n".join(sample_lines)

    return f"""<?xml version="1.0" encoding="UTF-8"?>
<DecentSampler pluginVersion="1">
  <!-- ARP Pro Soloist – {sound_name} -->
  <!-- {len(regions)} samples, chromatic mapping -->

  <ui width="{DS_UI_WIDTH}" height="{DS_UI_HEIGHT}" bgColor="ff0c0d10" bgImage="">
    <tab name="main">
      <!-- Title -->
      <label x="10" y="8" width="400" height="22"
             text="ARP Pro Soloist  ·  {sound_name}"
             textColor="fff2a33a" fontSize="16" fontStyle="bold"/>
      <!-- ADSR knobs -->
      <labeled-knob x="20"  y="50" label="Attack"  type="float"
        minValue="0.0" maxValue="4.0"  value="0.01"
        parameterName="ENV_ATTACK"  style="round_rect" textColor="ffe8e6df" textSize="11"/>
      <labeled-knob x="110" y="50" label="Decay"   type="float"
        minValue="0.0" maxValue="4.0"  value="0.1"
        parameterName="ENV_DECAY"   style="round_rect" textColor="ffe8e6df" textSize="11"/>
      <labeled-knob x="200" y="50" label="Sustain" type="float"
        minValue="0.0" maxValue="1.0"  value="1.0"
        parameterName="ENV_SUSTAIN" style="round_rect" textColor="ffe8e6df" textSize="11"/>
      <labeled-knob x="290" y="50" label="Release" type="float"
        minValue="0.0" maxValue="8.0"  value="0.6"
        parameterName="ENV_RELEASE" style="round_rect" textColor="ffe8e6df" textSize="11"/>
      <!-- FX knobs -->
      <labeled-knob x="430" y="50" label="Reverb"  type="float"
        minValue="0.0" maxValue="1.0"  value="0.0"
        parameterName="FX_REVERB_WET" style="round_rect" textColor="ffe8e6df" textSize="11"/>
      <labeled-knob x="520" y="50" label="Chorus"  type="float"
        minValue="0.0" maxValue="1.0"  value="0.0"
        parameterName="FX_CHORUS_MIX" style="round_rect" textColor="ffe8e6df" textSize="11"/>
      <labeled-knob x="610" y="50" label="Low Pass" type="float"
        minValue="200" maxValue="22000" value="22000"
        parameterName="FX_FILTER_FREQ" style="round_rect" textColor="ffe8e6df" textSize="11"/>
      <labeled-knob x="700" y="50" label="Volume" type="float"
        minValue="0.0" maxValue="1.0"  value="0.8"
        parameterName="MASTER_VOLUME" style="round_rect" textColor="fff2a33a" textSize="11"/>
    </tab>
  </ui>

  <groups>
    <group ampVelTrack="1.0"
           attack="{{ENV_ATTACK}}" decay="{{ENV_DECAY}}"
           sustain="{{ENV_SUSTAIN}}" release="{{ENV_RELEASE}}"
           volume="{{MASTER_VOLUME}}">
{samples_xml}
    </group>
  </groups>

  <effects>
    <effect type="lowpass" resonance="0.7" frequency="{{FX_FILTER_FREQ}}"/>
    <effect type="reverb"  roomSize="0.6" damping="0.5"
            wetLevel="{{FX_REVERB_WET}}" dryLevel="1.0" width="0.9"/>
    <effect type="chorus"  mix="{{FX_CHORUS_MIX}}" modDepth="0.5" modRate="0.4"/>
  </effects>

</DecentSampler>
"""


# ─── Main ─────────────────────────────────────────────────────────────────────

def main():
    DS_DIR.mkdir(parents=True, exist_ok=True)

    sfz_files = sorted(SFZ_DIR.glob("*.sfz"))
    print(f"Generating Decent Sampler presets for {len(sfz_files)} sounds…")

    generated = []
    for sfz in sfz_files:
        sound_name = sfz.stem
        ds_path    = DS_DIR / f"{sound_name}.dspreset"

        regions = parse_sfz(sfz)
        if not regions:
            print(f"  ⚠ {sound_name}: no regions parsed, skipping")
            continue

        # Path from ds_presets/ARP_ProSoloist/ up to project root, then into sf2_wav
        wav_rel = f"../../sf2_wav/ARP_ProSoloist/{sound_name}"

        xml = make_dspreset(sound_name, regions, wav_rel)
        ds_path.write_text(xml, encoding="utf-8")
        generated.append(ds_path.name)
        print(f"  ✓ {sound_name}  ({len(regions)} regions)")

    print(f"\n✓ {len(generated)} .dspreset files in  ds_presets/ARP_ProSoloist/")
    print()
    print("── To install in Decent Sampler ──────────────────────────────────────────")
    print("  1. Copy  ds_presets/ARP_ProSoloist/  →")
    print("           ~/Documents/Decent Sampler/Presets/ARP Pro Soloist/")
    print("  2. Copy  sf2_wav/ARP_ProSoloist/     →")
    print("           ~/Documents/Decent Sampler/Presets/ARP Pro Soloist/")
    print("           (keep folder structure intact so relative paths resolve)")
    print("  3. Open Decent Sampler — the library appears under ARP Pro Soloist")


if __name__ == "__main__":
    main()
