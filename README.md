# Lyman Bar Analyzer (VST3)

**by Blacklight Spectrum Tools**

*[Leer en español](README.es.md)*

A reference spectrum analyzer that shows energy per frequency band as
**bars** (like a graphic EQ) or as a detailed **curve**, so you can see which
bands stand out and by how much, and decide what to compress or EQ. It also
checks phase, stereo width and loudness for streaming.

It never changes your mix: it is a meter. The only control that touches
the audio is the Mono / Side listen button, which only works while you
listen and turns itself off on export.

**Free. Really.** No trial, no account, no expiry. What's free today stays
free.

Lyman is free. If it helps you, you can support its development (signing the
installer, the Mac version):

[![Support Lyman on Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/blacklightspectrumtools)

## Download

**[Download the latest version (Windows installer)](https://github.com/blacklight-spectrum-tools/LymanBarAnalyzer/releases/latest)**

Run `Lyman-Bar-Analyzer-...-Windows-Setup.exe`, then rescan plug-ins in your
DAW. The installer puts the plugin in `C:\Program Files\Common Files\VST3\`
and can be removed from Windows Settings → Apps.

> **Windows may show "Windows protected your PC".** The installer is not
> code-signed yet, so SmartScreen does not recognise it. Click
> **More info → Run anyway**. The installer is built automatically by
> GitHub from the source code in this repository.

Prefer to copy it yourself? Each release also has a `.zip` with the
`.vst3` folder.

![Spectrum tab, bars in M/S view with Guide on: bars above the reference light up and show by how many dB, Side in cyan, mix zones above the graph](docs/images/spectrum.png)

![Spectrum tab, curve style in M/S view: Mid in purple, Side as a cyan shadow](docs/images/spectrum-curve.png)

![Phase tab: goniometer, phase correlation, low end mono check and L/R balance](docs/images/phase.png)

![Master tab on the master: integrated loudness, True Peak, PLR and what each streaming platform does with your level](docs/images/master.png)

**New in 1.6**

![Ghost: the bass (peach) over the kick, picked from another Lyman in the same project; the energy both share is tinted](docs/images/ghost.png)

![Graph top lowered to -18 dB: the top number turns yellow and the bar that goes past it gets a yellow mark](docs/images/graph-top.png)

**New in 1.5**

![Guide on a vocal track: zones named above the graph; hovering one shows its range, what it does and how far it is from the reference](docs/images/guide.png)

![On a channel the Master tab becomes Loudness: no streaming table, headroom and dynamics for that element instead](docs/images/loudness-channel.png)

![MONO listen button locked: yellow frame around the window and MONO CHECK in place of the logo; exports are never affected](docs/images/mono.png)

![Redesigned settings menu: curve speed, range, peak hold, listen mode, colour themes and large readings](docs/images/settings-menu.png)

![Graphite theme: neutral grey for long sessions, with the brand lilac only where it matters](docs/images/graphite.png)

**More**

![Hover readout in M/S: how far Side is from Mid at that frequency and what it means](docs/images/ms-hover.png)

![Hover readout on a frozen curve: the kick at 60.2 Hz, its musical note and how far it is from the reference](docs/images/spectrum-hover.png)

![Per-band phase warning: red marks on the bands that would cancel when summed to mono, with what to check](docs/images/phase-warning.png)

![Curve in M/S with infinite peak hold: the thin lines are the loudest each frequency got in the whole song](docs/images/curve-hold.png)

## Compatibility

VST3 plugin for **Windows**, compatible with any DAW that loads VST3
plugins: FL Studio, Ableton Live, Cubase, Studio One, Reaper, Bitwig,
Cakewalk, Reason 12+ and others.

Tested so far in FL Studio. Pro Tools (AAX) and macOS (AU / VST3) builds
are planned.

## Features

**Spectrum tab**
- 28 bars, logarithmically spaced from 20 Hz to 20 kHz, calibrated: a tone
  at -20 dBFS reads -20 in its bar.
- Real low-end resolution: below 240 Hz each bar has its own filter, so
  neighbouring bands are 38 dB apart. Kick and bass land in different bars.
- **Bars or Curve** style. Bars react instantly (to decide); the curve is
  averaged like most analyzers (to compare), with 240 points and ~3 Hz resolution in
  the low end, so kick and bass notes show as separate peaks. Curve speed:
  Fast / Normal / Slow.
- Compression reference line: whatever goes above it lights up and shows by
  how many dB it exceeds it (e.g. `+3.2`), the number you need for the
  threshold.
- Peak hold on every bar: normal (falls after 1 s) or **infinite** (the
  loudest each band got in the whole song; double-click to reset).
- **Freeze** the display to study it (meters keep running).
- **Hover readout:** frequency, musical note (e.g. `52 Hz · G#1 +3¢`),
  level and distance to the reference. In M/S it also tells you how far
  Side is from Mid and what that means (mostly mono, stereo, wide, or
  phase cancellation risk).
- **Per-band phase warning:** a red mark on any band that would cancel when
  summed to mono, with what to check (polarity, L/R delay, widener). Tuned
  not to fire on normal stereo (reverbs, pads).
- Tilt (0 / 3 / 4.5 dB per octave) to judge tonal balance. Use 0 when
  setting a compressor threshold.
- L/R level meter with intensity zones (-12, -6 and -1 dB), Peak, RMS and
  short-term LUFS readouts, plus a latching CLIP light (click to reset).
- Sum or M/S view: in M/S the Side channel is drawn in cyan, so you can see
  which frequencies are wide and which sit in the center.
- Vertical range 60 / 72 / 84 dB, in the settings menu (gear next to the
  logo).
- **Graph top:** 0 dBFS by default, so you see the real headroom up to the
  clip. You can lower it to -6, -12 or -18 dB to make quiet tracks bigger,
  the way many analyzers show it; the top number turns yellow and any bar
  that goes past it gets a yellow mark. The L/R meter always stays in real
  dBFS.
- **Peak readout in Curve:** hovering snaps to the nearest peak and shows
  its exact frequency and note (`Peak 49.0 Hz · G1 -2¢`), so you can tune a
  kick or an 808. Hold **Shift** to read exactly where the mouse is. Below
  60 Hz the note is marked as approximate.
- **Listen to a zone:** with Guide on, click a zone name (Growl, Mud...) to
  hear only that range. Ctrl + click and hold on the graph to hear a narrow
  band around the cursor and drag to sweep it. Momentary, never saved with
  the project, and off on export.
- **Ghost:** overlay another Lyman from the same project (for example the
  bass over the kick), picked by track name, to see where they share the
  same frequencies. The other channel shows in peach; the energy both share
  is tinted. It reconnects by itself when you open the project. Works
  between plug-ins loaded in the same DAW process.
- **Guide:** instrument zones above the graph (vocal, kick, bass / 808,
  snare, guitar, keys, or the whole mix). Picked automatically from the
  track name ("Lead Vox", "Kik", "808"...) or by hand. Hover a zone to see
  its range, what it does, what happens if there is too much or too little,
  and how far it is from the reference. A zone lights up when something in
  it passes the reference.

**Phase tab**
- Goniometer with Auto scale or Level scale (the edge is 0 dBFS).
- Phase correlation meter from -1 to +1 with a warning light: green
  (mono-safe), yellow (very wide, check in mono), red below -0.3 (parts of
  the mix cancel out when summed to mono).
- Minimum / maximum correlation reached while playing, with reset.
- Low end check: correlation of everything below 120 Hz, with its own
  light. Tells you whether the width is in the bass, where it hurts, or
  only in the highs.
- L/R balance meter.

**Master tab**
- Loudness per ITU-R BS.1770 / EBU R128: **Integrated** (the whole song,
  the number streaming platforms use), Momentary, Short-term, LRA
  (loudness range) and maximums, with reset.
- **True Peak** with 4x oversampling (the peak between samples, the one that
  distorts on MP3/AAC conversion), a light for -1 dBTP and a clip counter.
- **PLR** (True Peak minus Integrated): how much punch is left. Warns when
  the master is over-compressed.
- What Spotify, YouTube, Apple Music, Amazon / TIDAL and Deezer would do
  with your level.
- **Knows where it is:** the DAW sends the track name (FL Studio does). On
  the master you get the streaming table; on a channel or bus the tab is
  called **Loudness** and shows what helps there instead (compare LUFS
  between channels, keep headroom). Auto / Master / Channel buttons if you
  need to override it.

**Anywhere:**
- **MONO / SIDE listen button** in the header: hold it to listen, release to
  go back to stereo; right-click (or Shift+click) to lock it. It can be
  linked to a MIDI pad (in FL Studio: right-click the "Listen" parameter →
  Link to controller). It never stays on: a project always opens in stereo,
  and exports are never affected.
- A DC offset warning in the header.
- **Check for updates** in the settings menu opens the download page in
  your browser. Lyman itself never connects to the internet.
- Colour themes in the settings menu: **Blacklight**, **Graphite** (neutral,
  for long sessions) and **Dim** (dark rooms), plus colour-blind safe alerts.
  Your choice is shared by every Lyman you open.
- **Large readings** mode for screen recording and teaching: bigger numbers
  and labels that stay readable in a compressed video.

The window is resizable and remembers its size and last open tab.

## Using it

1. Rescan plugins in your DAW. In FL Studio: **Options → Manage Plugins →
   Find plugins**.
2. Insert **"Lyman Bar Analyzer"** on the track or bus you want to
   measure. It shows the signal exactly as it is at that point of the chain:
   in the last slot you see what the channel really sends out; before a
   compressor you see what the compressor receives. You can also use two
   instances, one before and one after a plugin, to compare.
3. Move the **compression reference** slider to the level where you want
   the compressor to start working. Whatever goes above it is highlighted,
   and the number on top tells you by how much.
4. Open the **Phase** tab to check stereo width and mono compatibility.
5. On the master, open the **Master** tab, press **Reset** and play the
   whole song to read its integrated loudness, True Peak and PLR.

## Roadmap (free version)

Everything below is planned for the **free** version. No dates: each release
ships when it is tested in real mixes.

**1.6 — released**

- [x] Ghost: another Lyman from the project over yours (kick vs bass), with
      the shared energy tinted
- [x] Listen to a Guide zone, or sweep a band with Ctrl + click
- [x] Hover readout snaps to the nearest peak in Curve (exact note; Shift
      to read where the mouse is)
- [x] Adjustable graph top (0 / -6 / -12 / -18 dB)
- [x] Check for updates in the settings menu; the installer replaces the
      previous version cleanly

**1.5 — released**

- [x] Guide: instrument zones (vocal, kick, bass / 808, snare, guitar, keys,
      mix), picked from the track name
- [x] Master tab aware of the channel it is on (streaming table only on the
      master; Loudness view on channels and buses)
- [x] Large readings mode for screen recording and teaching
- [x] Colour themes: Graphite (neutral), Dim and colour-blind safe alerts
- [x] Redesigned settings menu and tooltips; listening warning that no longer
      covers the graph

**1.4 — released**

- [x] Smoother, more detailed curve: averaged like most analyzers, ~3 Hz resolution in the
      low end (kick and bass notes show as separate peaks)
- [x] Vertical range (60 / 72 / 84 dB) and a settings menu
- [x] Freeze and infinite peak hold (the loudest each band got in the whole song)
- [x] Hover readout: frequency, musical note, level, distance to the reference,
      and Mid/Side verdict per frequency
- [x] Mono / Side listen button (hold to listen; turns itself off on export)
- [x] Per-band phase warning (red mark where a band would cancel in mono)

**1.7 — next**

- [ ] Clash warning measured at the same moment (so it sees your sidechain):
      how often two channels are loud in the same band at the same time
- [ ] New look: a redesigned interface with the materials of the Blacklight
      series (same layout and readings, easier on the eyes with more data
      on screen)

**Later**

- [ ] 31-band ISO view
- [ ] macOS (AU and VST3)

Ideas and feedback are welcome in
[Issues](https://github.com/blacklight-spectrum-tools/LymanBarAnalyzer/issues).

## FAQ

**Why does Lyman look lower than other analyzers?**
Many analyzers show the graph from -18 dB down and add a slope of 4.5 dB per
octave by default. Lyman starts at 0 dBFS so you see the real room up to the
clip, and uses a 0 dB tilt. The values are the same: a band at -38 dB reads
-38 in both. To compare them side by side, set Tilt to 4.5 and lower the
**Graph top** to -18 dB in the settings menu.

**Why does a quiet channel still show the same spectrum when I lower its fader?**
In almost every DAW, plug-ins on a channel sit before its fader, and no
plug-in can read the fader. The shape of the spectrum doesn't change with
volume; to compare levels between channels, check them on a bus or the
master.

## Building from source

Only needed if you want to change the code; the installer above is all you
need to use Lyman.

**Requirements:** Git, CMake 3.15 or newer, and Visual Studio 2022 or newer
(or its Build Tools) with the "Desktop development with C++" workload. JUCE
is included as a git submodule.

```
git clone --recurse-submodules https://github.com/blacklight-spectrum-tools/LymanBarAnalyzer.git
cd LymanBarAnalyzer
cmake -S . -B build -A x64
cmake --build build --config Release
```

If you cloned without `--recurse-submodules` and the `JUCE/` folder is
empty, run `git submodule update --init`.

The plugin is built at
`build/BarSpectrumAnalyzer_artefacts/Release/VST3/Lyman Bar Analyzer.vst3`.
The build also tries to copy it to `C:\Program Files\Common Files\VST3\`;
that needs administrator rights, so a final `Permission denied` only means
you have to copy the `.vst3` folder there by hand (or pass
`-DLYMAN_COPY_AFTER_BUILD=OFF`).

Earlier builds (version 1.0 and "Bar Spectrum Analyzer Dev") use different
plugin IDs, so they can stay installed next to Lyman and your old projects
keep finding them.
