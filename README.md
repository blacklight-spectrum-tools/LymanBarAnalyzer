# Lyman Bar Analyzer (VST3 + AU + standalone)

**by Blacklight Spectrum Tools**

*[Leer en español](README.es.md)*

A reference spectrum analyzer that shows energy per frequency band as
**bars** (like a graphic EQ) or as a detailed **curve**, so you can see which
bands stand out and by how much, and decide what to compress or EQ. It also
checks phase, stereo width and loudness for streaming. It runs as a VST3 or
Audio Unit (AU) plug-in in your DAW, or as a standalone app, on Windows and Mac.

It never changes your mix: it is a meter. The only control that touches
the audio is the Mono / Side listen button, which only works while you
listen and turns itself off on export.

**Free. Really.** No trial, no account, no expiry. What's free today stays
free.

Lyman is free. If it helps you, you can support its development (signing the
Windows installer, the next plugins):

[![Support Lyman on Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/blacklightspectrumtools)

## Download

**[Download the latest version (Windows and Mac installers)](https://github.com/blacklight-spectrum-tools/LymanBarAnalyzer/releases/latest)**

**Windows:** run `Lyman-Bar-Analyzer-...-Windows-Setup.exe`, then rescan plug-ins in your
DAW. The installer puts the plugin in `C:\Program Files\Common Files\VST3\`,
the standalone app in the Start menu (optional, ticked by default) and, if you tick it, the user manual
(PDF). Install over an earlier version: your projects and settings are kept.
It can be removed from Windows Settings → Apps.

> **Windows may show "Windows protected your PC".** The installer is not
> code-signed yet, so SmartScreen does not recognise it. Click
> **More info → Run anyway**. The installer is built automatically by
> GitHub from the source code in this repository.

**Mac (Apple Silicon and Intel, macOS 10.13 or later):** open
`Lyman-Bar-Analyzer-...-Mac.pkg`. It is signed and notarized by Apple, so it
installs without warnings. Under **Customize** you choose the Audio Unit
(Logic Pro, GarageBand), the VST3 and the standalone app; all three are
ticked. There is also a `-Mac-manual.zip` to copy the files yourself.

Prefer to copy it yourself? Each release also has a `.zip` with the
`.vst3` folder.

**User manual:** every function explained, with screenshots:
[English](https://blacklightspectrumtools.com/en/lyman/manual/) ·
[Español](https://blacklightspectrumtools.com/lyman/manual/)

![Spectrum tab, bars in M/S view: bars above the reference light up and show by how many dB, Side in cyan](docs/images/spectrum.png)

![Curve style: kick and bass notes show as separate peaks](docs/images/spectrum-curve.png)

![Phase tab: goniometer, phase correlation, low end mono check and L/R balance](docs/images/phase.png)

![Master tab on the master: integrated loudness, True Peak, PLR and what each streaming platform does with your level](docs/images/master.png)

**New in 1.8**

![Quick check: seven readings in one list with their lights; hover a row to see what it measures and where to look](docs/images/quick-check.png)

**New in 1.7**

![Clash warning: with Ghost on, a magenta hatched strip marks the bands where both channels are loud at the same time](docs/images/clash.png)

![The same kick and bass with sidechain: they take turns, so there is no clash even though their spectra overlap](docs/images/ghost.png)

![Hold: the average of 3 seconds stays as a dotted mint line, level matched, while the live graph is the "after"](docs/images/hold.png)

![Custom tilt: your own slope and pivot frequency](docs/images/tilt-custom.png)

![Listening to a zone: how much of the mix it carries, and the same zone in the ghost channel](docs/images/zone-weight.png)

![Standalone app: measures a microphone, a line input or what your PC is playing](docs/images/standalone.png)

![Clean metal: the same chassis without scratches](docs/images/clean-metal.png)

![Graphite with clean metal: neutral grey for long sessions](docs/images/graphite.png)

**More**

![Guide: instrument zones above the graph; a zone lights up when something in it passes the reference](docs/images/guide.png)

![On a channel the Master tab becomes Loudness: no streaming table, headroom and dynamics for that element instead](docs/images/loudness-channel.png)

![MONO listen button locked: yellow frame and MONO CHECK in the header; exports are never affected](docs/images/mono.png)

![Graph top lowered to -18 dB: the top number turns yellow and the bar that goes past it gets a yellow mark](docs/images/graph-top.png)

![Peak readout in Curve: the kick at 52.1 Hz, its musical note and how far it is from the reference](docs/images/spectrum-hover.png)

![Hover readout in M/S: how far Side is from Mid at that frequency, with a phase cancellation warning and what to check](docs/images/ms-hover.png)

## Compatibility

Works in any DAW that loads VST3 (Windows and Mac) or Audio Unit (AU)
(Mac). Also as a Standalone app, without a DAW. Pro Tools? Not yet: it uses
AAX.

**System requirements**
- Windows 10 or 11 (64-bit), or macOS 10.13 or later on an Apple Silicon or
  Intel Mac; and a DAW that loads 64-bit VST3 or AU plug-ins (or the
  standalone app).
- Minimum: a processor with 2 cores and 4 threads, 4 GB of RAM and
  integrated graphics.
- Recommended: a processor with 4 cores and 8 threads, and 8 GB of RAM.
- Memory: about 150 MB for the first Lyman in a project, and 1–2 MB for each
  one you add.
- On a modest computer, close the Lyman windows you are not looking at:
  measuring with the window closed uses almost no processor; drawing the
  graph is what costs.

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
- Tilt (0 / 3 / 4.5 dB per octave) to judge tonal balance, or **Custom**:
  your own slope (-3 to +9 dB per octave) and pivot frequency (right-click
  any TILT button). Use 0 when setting a compressor threshold.
- **Hold (before / after):** captures the average of the next 3 seconds as a
  dotted mint line (bars and curve), level matched, so you compare tone and
  not volume. The live graph is the "after"; click again to clear it.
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
  band around the cursor and drag to sweep it. While you listen, Lyman shows
  how much of the mix that zone carries (`22% of the mix · -6.6 dB vs
  total`), and with Ghost on, the same zone in the other channel.
  Momentary, never saved with the project, and off on export.
- **Ghost:** overlay another Lyman from the same project (for example the
  bass over the kick), picked by track name, to see where they share the
  same frequencies. The other channel shows in peach; the energy both share
  is tinted. It reconnects by itself when you open the project. Works
  between plug-ins loaded in the same DAW process.
- **Clash warning (with Ghost):** Lyman compares both channels moment by
  moment, and a magenta hatched strip marks the bands where both are loud
  *at the same time*; hover it to see how often. Because it looks at the
  same instant, it sees your sidechain: a kick and a bass that take turns
  show little or no clash, even if their spectra overlap.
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
- **Quick check:** everything Lyman measured in one list (True Peak,
  loudness, PLR, LRA, low end in mono, phase and balance), with the same
  lights as each meter. Hover a row to see what it measures and where to
  look; low end, phase and balance take you to the Phase tab. Off by default.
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
  for long sessions) and **Dim** (dark rooms), plus colour-blind safe alerts
  and **Clean metal** (the chassis without scratches). Your choice is shared
  by every Lyman you open.
- **User manual** in the settings menu: opens the manual on the Blacklight
  site, in Spanish if your Windows is in Spanish and in English otherwise.
- **Large readings** mode for screen recording and teaching: bigger numbers
  and labels that stay readable in a compressed video.

The window is resizable (from 640 × 420 to 1920 × 1200) and remembers its
size and last open tab.

**Standalone app** (Start menu → Lyman Bar Analyzer): measures any input
without a DAW: a microphone, a line input, or what your PC is playing
through a virtual audio cable or Windows "Stereo Mix". Pick the input in
**Options** (top left). It never sends sound to your speakers, so there is no
feedback. **Keep window on top** in the settings menu leaves it floating
over other apps.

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

**1.8 — released**

- [x] Quick check in the Master tab: a last look before you export
- [x] Ready for Blacklight Link with Planck, our free tube EQ (coming in
      January 2027)
- [x] Windows: the DAW no longer freezes when you remove Lyman, and Lyman
      opens in Premiere Pro

**1.7 — released**

- [x] New look with the materials of the Blacklight series, plus Clean metal
- [x] Clash warning measured at the same moment (it sees your sidechain)
- [x] Hold (before / after), averaged over 3 seconds and level matched
- [x] Custom tilt (slope and pivot)
- [x] Zone weight while you listen to a zone
- [x] Standalone app
- [x] User manual (English and Spanish), on the site, as a PDF and in the
      installer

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

**Later**

- [ ] 31-band ISO view
- [x] macOS (AU and VST3), since 1.7.1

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
`build/BarSpectrumAnalyzer_artefacts/Release/VST3/Lyman Bar Analyzer.vst3`
and the standalone app at
`build/BarSpectrumAnalyzer_artefacts/Release/Standalone/Lyman Bar Analyzer.exe`.
The build also tries to copy it to `C:\Program Files\Common Files\VST3\`;
that needs administrator rights, so a final `Permission denied` only means
you have to copy the `.vst3` folder there by hand (or pass
`-DLYMAN_COPY_AFTER_BUILD=OFF`).

Earlier builds (version 1.0 and "Bar Spectrum Analyzer Dev") use different
plugin IDs, so they can stay installed next to Lyman and your old projects
keep finding them.

## License

Free for personal and commercial use: your songs and mixes are yours. Please
don't resell Lyman or re-upload the installer elsewhere; share the link to the
website or this repository instead. The source code is public so you can
review it, but it isn't open source. Full text:
[blacklightspectrumtools.com/en/license](https://blacklightspectrumtools.com/en/license/).
