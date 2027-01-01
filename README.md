# CEMPLAY - CosmosEx Media Player 1.7

(c) 2026 - Atarinside.com, after `cemediap` by Thomas Bernard. Licensed under the GNU GPL v2 or later.

*Version française : [LISEZMOI.md](LISEZMOI.md)*

A GEM audio player for Atari ST, STE, Mega STE and TT computers fitted with a CosmosEx.
The CosmosEx's Raspberry Pi decodes the file with ffmpeg (MP3, OGG, FLAC, WMA, WAV, M4A...).
The Atari receives the sound over the ACSI port and plays it.

Two versions, built from the same sources:
- `CEMPLAY.PRG`: a regular program. It takes over the screen while it runs.
- `CEMPLAY.ACC`: a desk accessory. Its window floats over the desktop or another GEM program,
  and the music keeps playing when the window is closed.

The interface is in French by default. Click **FR/EN** (or press **L**) to switch to English; the choice is remembered.

It replaces `cemediap.ttp` (prototype by Thomas Bernard, 2016) and uses the same protocol on the CosmosEx side.
`cemediap.ttp` is no longer needed: the playback service is part of the CosmosEx main software
("media streaming" module); `cemediap.ttp` was only the Atari-side player, which CEMPLAY replaces.
Nothing needs to be changed on the Raspberry Pi, apart from having ffmpeg installed (see below).

## Installation

`CEMPLAY.PRG` and `CEMPLAY.ACC` are in the repository's `bin/` folder, and can be downloaded from the *Releases* page.
The `cosmosex/` folder holds ffmpeg for the CosmosEx Raspberry Pi, if needed (see "CosmosEx side").

Requirement: ffmpeg must be present on the CosmosEx, as `/usr/local/bin/ffmpeg` (see "CosmosEx side").

**Program**
1. Copy `CEMPLAY.PRG` to a **writable** drive (hard disk, or a CosmosEx drive).
   The CosmosEx config drive is read-only: the program runs from there,
   but cannot save its settings or the playlist.
2. Run `CEMPLAY.PRG`. If the saved playlist is not empty, the first track starts by itself
   (this can be turned off with the **settings** button, **Startup**).
3. Optional: to play a file by double-clicking it, use *Options > Install application*
   on `CEMPLAY.PRG`, with document type `MP3` (then `OGG`, `FLA`, `M3U`...).
   A double-clicked M3U file is opened as a playlist, from any drive (only the tracks it lists
   must be on a CosmosEx drive). What happens to the usual list is set with the **settings** button
   (see "The window").

**Accessory**
1. Copy `CEMPLAY.ACC` to the root of the boot drive (for example `C:\`), then reboot.
2. Open it from the *Desk > CosmosEx Player* menu. On first opening, if the playlist is not empty,
   the first track starts by itself.
3. Closing the window does not stop the music: use Stop for that.

Both versions can be installed at the same time, but they cannot play together
(same hardware: DMA sound, ACSI bus, CosmosEx stream). This is checked at startup:
- if the accessory is in use (window open or playing), `CEMPLAY.PRG` shows a message and exits
  at once, without touching the CosmosEx: the accessory keeps playing.
  Stop playback and close the accessory window, then run the program again;
- if the program is running, the accessory refuses to open (multitasking systems).

On a 1 MB machine, the accessory and the program do not fit in memory together
(seen under emulation): install one or the other.

## The window

- **Line 1**: track title (tag), otherwise the file name. If it is too long, it scrolls.
- **Line 2**: artist / album, otherwise the path. It scrolls too when it is too long.
- **Line 3**: state, elapsed time, track number, sample rate of the track playing, stereo/mono.
  A new quality setting only shows on its button until the next track.
- **Buttons**: previous, play/pause (a single button: it shows ▶ when stopped or paused, ‖ while
  playing), stop, next, visualizer, settings, then volume (`-` / bar / `+`).
  When stopped, previous and next only move the selection; play then starts that track.
  Play with an empty list opens **+File**.
  Volume has 20 steps of 2 dB: far left is muted, far right is full volume.
  The percentage is shown in the bar. You can click directly in the bar.
  The saved volume is applied at startup, when the accessory opens and at every playback start
  (another program, or the control panel, may have changed it in between):
  the display always matches the real setting.
- **Settings** (three sliders): two settings, saved in `CEMPLAY.INF`.

  **Startup**: **Play** (default) starts the first track at launch when a playlist is loaded,
  **Wait** lets you press play yourself (`AUTOPLAY=1` or `0`).

  **Files**: what happens to the usual list (`CEMPLAY.M3U`) when the program is
  started by double-clicking a file (MP3, M3U...):
  - **Append**: the file, or the tracks of the playlist, are added at the end of the usual list;
  - **New** (default): the opened file makes a separate list, and `CEMPLAY.M3U` is not overwritten
    when quitting: the usual list comes back next time;
  - **Replace**: the opened file becomes the new usual list.

  The choice is saved as `ARGMODE=0`, `1` or `2`. In the accessory, which is never started by a
  double-click, the button only shows the **Startup** setting.
- **Window title**: name and version number.
- **Shuffle**, **Rep** (off / all / one track), **quality** (50 or 25 kHz with DMA sound, 15 or 10 kHz on the YM),
  **FR/EN** (language), **?** (info).
  With **Rep: off**, playback stops after the last track, and **next** does nothing on the last track:
  only **Rep: all** goes back to the start. In **shuffle** mode, every track plays once per round; a track
  started by hand plays at once and the tracks not played yet follow it, and adding or removing tracks
  does not bring back the ones already played.
- **Playlist**: click = select, double-click = play. The current track is marked with an arrow,
  and the selection follows it from one track to the next.
  The window's scroll bar scrolls the list.
- **+File** adds one file; a file already in the list is refused with a message.
  **+Dir** adds every audio file of a folder (pick any file in that folder); files already in the list are skipped.
  **Del** removes the selected line; if it is the track playing, playback moves on to the next one.
  **Clear** empties the list. **Shift + up / down arrows** move the selected track.
  **Open** and **Save** load and save an M3U playlist. **Save** refuses an empty list,
  and asks before overwriting an existing file.

**Size**: the grip in the bottom-right corner (three small diagonals, right of **Save**) sets the height
(number of list lines, from 3 to the maximum the screen allows) and the width (from the normal width up to
the screen width, 120 characters at most). The buttons do not move: the extra width goes to the texts and
the list, and the bottom row follows the bottom of the list. The size is saved.

The window can be moved like any GEM window. Closing it quits the program;
in the accessory it just closes and the music keeps playing.

## Visualizer

The small-bars button (or the **V** key) opens a separate, movable window that follows the music.
A click in that window (or the **M** key) switches to the next mode:
- **VU meter**: left and right levels, with a peak marker that falls slowly;
- **Oscilloscope**: the waveform;
- **Spectrum**: bars per frequency band (8 bands on STE, 12 on Mega STE, 24 on TT);
- **Waterfall**: scrolling spectrum, TT only.

**Size**: drag the grip in the bottom-right corner (three small diagonals) with the mouse. A frame follows
the pointer; the new size is applied when the button is released. From 64 × 24 to 320 × 200 pixels,
never larger than the screen. It is saved in `CEMPLAY.INF`.

**Magnet**: move the visualizer close to an edge of the main window (less than 12 pixels) and it snaps to it
(below, above, right or left, aligned to a corner when close to one). While snapped, it follows the main
window when that one is moved or resized. To detach it, just move it away. The snapped state is saved.

No visualizer on an ST without DMA sound: the button is greyed out. In colour, bars go from green
to yellow to red, using the system colours: the desktop palette is not changed.
In monochrome, everything is black.

The visualizer only uses CPU time while its window is open. Sound is never affected
(it goes through DMA). Measured under emulation, CPU time taken by the visualizer:

| Machine | Frames per second | CPU time |
|---|---|---|
| 8 MHz STE | 8 to 10 | about a third |
| 16 MHz Mega STE | 12 to 15 | about a quarter to a third |
| 32 MHz TT | 20 to 25 | about a quarter to a third |

These figures are for the default size. When the window is enlarged, the visualizer lowers its own
frame rate so it never takes more than a third of the CPU. Measured: STE at 288 × 120, 5 to 6 frames
per second with no sound dropout; TT at 320 × 200, 17 to 25 frames per second.

**Blitter**: present on STE and Mega STE, absent on the TT. It speeds up drawing, not computation.
CEMPLAY turns it on during its drawing if it is off, then restores the setting. Measured gain on STE:
a frame is displayed in 16 ms instead of 37 ms.

## CosmosEx side: ffmpeg

The CosmosEx runs `/usr/local/bin/ffmpeg` to decode each track (path fixed in its software).
ffmpeg is not part of the CosmosEx automatic updates: it is installed separately, once.
Reference version: ffmpeg 3.2.2, the one from the official CosmosEx install script.

You need SSH access to the CosmosEx Raspberry (for example with PuTTY on Windows) and its credentials
(see the CosmosEx documentation). In the commands below, replace `USER` and `IP_ADDRESS` with the
CosmosEx ones; the IP address is shown by the CosmosEx config tool or by your router.

**1. Check whether it is already installed.** In the SSH session:

    /usr/local/bin/ffmpeg -version | head -n 1

- Answer `ffmpeg version 3.2.2 Copyright (c) 2000-2016 the FFmpeg developers` (or another version):
  nothing to do, CEMPLAY can use it.
- Answer `not found`: install it (step 2).

**2. Install it.** The official script (`ce_main_app/shellscripts/install_ffmpeg.sh` in the ce-atari repository)
downloaded a prebuilt ffmpeg from `nanard.free.fr`, which no longer answers. Two options:

*a) Copy a ready-made `ffmpeg` file*: the one in this repository's `cosmosex/` folder (ffmpeg 3.2.2, the same as
the official script), the one from another CosmosEx, or a backup (step 3). It is a single 14 MB file;
it only uses the basic system libraries (libc, libm, libz), present on any Raspbian.
From the PC, in a command prompt, with `pscp` (comes with PuTTY):

    pscp ffmpeg USER@IP_ADDRESS:/usr/local/bin/ffmpeg

then, in the SSH session:

    chmod 755 /usr/local/bin/ffmpeg
    /usr/local/bin/ffmpeg -version | head -n 1

MD5 of the 3.2.2 build from the official script, to check a copy (`md5sum /usr/local/bin/ffmpeg`):
`571159956d804f1c7178b9849d8e3ab5`.

*b) Build it on the Raspberry*, with the ce-atari repository settings (`ffmpeg_build/Makefile`):
1. On the PC, download `https://ffmpeg.org/releases/ffmpeg-3.2.2.tar.bz2` (still available),
   then send it: `pscp ffmpeg-3.2.2.tar.bz2 USER@IP_ADDRESS:/root/`
2. Check the free space with `df -h`: the build needs room on the SD card (`/`), count on a few GB.
   Don't build in `/tmp`, which can be too small ("No space left on device" error).
3. In the SSH session, build on the SD card, in the background with a log file
   (closing PuTTY won't stop it):

        mkdir -p /root/ffbuild/tmp && cd /root/ffbuild
        tar xjf /root/ffmpeg-3.2.2.tar.bz2
        mkdir build && cd build
        export TMPDIR=/root/ffbuild/tmp
        ../ffmpeg-3.2.2/configure --enable-gpl --disable-ffprobe --disable-ffserver --disable-debug --disable-doc --disable-libxcb --disable-xlib
        nohup make > build.log 2>&1 &

   `TMPDIR` makes the compiler write its temporary files on the SD card too.
   Follow the progress with `tail -f build.log` (Ctrl+C to leave). Building takes well over
   an hour on a CosmosEx. The compiler (`gcc`, `make`) must be present on the Raspberry.
4. When `make` is finished without an "Error" line at the end of `build.log`, install and check:

        cd /root/ffbuild/build
        make install-progs
        /usr/local/bin/ffmpeg -version | head -n 1

   Then free the space: `rm -rf /root/ffbuild`.

**3. Back it up (recommended).** Once ffmpeg is in place, keep a copy on the PC:

    pscp USER@IP_ADDRESS:/usr/local/bin/ffmpeg ffmpeg

With a new SD card, just put it back with option a).

## Titles in the list

The CosmosEx only shows short names (`MADONN~2.MP3`). CEMPLAY therefore reads the tags directly
from the files, in the background, visible lines first:
- MP3: ID3v2 (versions 2.2, 2.3, 2.4) and ID3v1;
- FLAC, OGG Vorbis, Opus: Vorbis comments.

The titles found are saved in the M3U playlist, so they show up immediately next time.

## Keyboard

| Key | Action |
|---|---|
| Space | Play / pause |
| S | Stop |
| N or right arrow | Next track (when stopped: select it) |
| P or left arrow | Previous track, or start of the track after 3 s (when stopped: select it) |
| Up / down arrows | Move the selection |
| Shift + up / down arrows | Move the selected track |
| Return / Enter | Play the selected track |
| Delete | Remove the selected track |
| + / - | Volume |
| A | Shuffle |
| R | Repeat |
| F / D | Add a file / a folder |
| O / E | Open / save an M3U playlist |
| V | Visualizer window |
| M | Next visualizer mode |
| L | French / English |
| K | Mouse off / on (see "YM and the mouse") |
| Help | Info |
| Q | Quit (accessory: close the window) |

Keys are read as characters, so they follow the Atari's keyboard layout (AZERTY or QWERTY).

## Files created

Next to the program, or at the root of the boot drive for the accessory:
- `CEMPLAY.INF`: volume, quality, shuffle, repeat, last folder, CosmosEx ACSI ID, language,
  visualizer (open or not, mode, size, snapped or not), window positions, window height and width,
  double-click setting.
- `CEMPLAY.M3U`: the playlist with titles, reloaded at startup (not created when the list is empty).

**Quitting**: the playlist is saved automatically in `CEMPLAY.M3U`. If music is playing (or paused),
the program asks "Quit anyway?", so a Q pressed by mistake doesn't stop the music. It asks
"Save it before quitting?" (Save / Quit / Cancel) instead when a modified playlist would not be kept
in full: a list opened from an M3U file (Save rewrites that file), or a separate list opened by
double-click in **New** mode (Save opens the file selector). When stopped with nothing to lose, it quits
at once. The accessory never asks: closing its window does not quit it.

**YM and the mouse**: on an ST without DMA sound, the mouse and the YM playback share the same interrupt
chip. While TOS handles a mouse movement, the next sample waits, and the sound drops. Press **K** to turn
the mouse off while listening (everything works from the keyboard), and **K** again to turn it back on.
The mouse comes back by itself for the file selector, the alerts, and when the program quits or the
accessory window closes.
- `CEMPLAY.LOG`: diagnostic log, only if an (empty) `CEMPLAY.DBG` file sits in the same place.

## What changes compared to cemediap

- Full GEM interface, playlist with titles, visualizer, desk accessory version.
- Automatic **gapless** track changes: the next track is opened while the end of the previous one is still playing.
- Sound keeps playing while you move the window or pick a file: the buffer is
  refilled from an interrupt (VBL), and only when the disk bus is free.
- The CosmosEx ACSI ID is detected automatically (no more CEMEDIA0..7).
- ST without DMA sound: playback through the YM chip (15 kHz mono, about half the CPU); the volume buttons
  are greyed out, since the volume cannot be set there.
- Accented letters missing from the Atari character set (Czech, Polish, Hungarian...) are shown without
  their accent (ř → r) instead of "?".
- Cleanly refuses a file that is not on a CosmosEx drive.

## TT

Likely causes of `cemediap` crashing on a TT, all fixed here (CEMPLAY works on a real TT):

1. **68030 cache**: the CosmosEx writes the track info to memory by DMA, but the CPU read
   the stale value from its cache. CEMPLAY clears the cache after every DMA read.
2. **Timeouts counted in loop iterations**: much shorter at 32 MHz.
   CEMPLAY counts them with the 200 Hz timer, independent of CPU speed.
3. **Stream close**: `cemediap` opened a new stream again after stopping (missing return instruction).
4. **TT-RAM**: CEMPLAY is flagged "ST-RAM only" and allocates its buffers in ST-RAM,
   because DMA (disk and sound) cannot see TT-RAM.

## What was tested

On real hardware: Mega STE and TT, version 1.4 (program and accessory).

Under the Hatari 2.4.1 emulator with EmuTOS 1.3:
- STE, Mega STE, TT with 16 MB of TT-RAM, ST;
- low, monochrome high and TT medium resolutions;
- playback, gapless track changes, keyboard, mouse, file selector, language switch;
- accessory: loading at boot, opening from the Desk menu, music with the window closed;
- titles read from tags (MP3, FLAC, OGG, Opus);
- visualizer: all 4 modes, colour and monochrome, with and without blitter, scrolling title, resizing;
- volume: percentage, setting applied at startup and at every playback start;
- single play/pause button, first track played automatically at startup;
- window height, visualizer magnet (snapping, following, saved settings);
- program refusing to start while the accessory is playing;
- CosmosEx detection with a real ACSI hard disk on the bus;
- version 1.6: settings button and its 3 modes, MP3 and M3U passed at startup, window width,
  Shift + arrows, previous / next when stopped, deleting the track playing, empty list, overwrite
  and duplicate messages, rate shown for the track playing, `*.M3U` filter from the first use;
- version 1.6.1: shuffle order kept when the list changes, track started by hand in shuffle mode,
  next on the last track with Rep: off, selection following the track playing, "stereo" in full;
- version 1.6.2: question when quitting with a modified playlist (Save, Quit, Cancel);
- version 1.7: Startup setting, question when quitting during playback, K key (mouse off / on),
  "mono" in YM, greyed volume buttons on ST, letters without accent instead of "?", list text no longer
  leaving marks on the right. YM playback tested on a real STE set up as an ST (by Pavel Puchala).

Hatari does not emulate the CosmosEx, so these tests use a synthetic sound instead of the stream.

## Limits

- No fast forward and no seeking: the CosmosEx does not allow it without changing its software.
- No total duration: the CosmosEx only sends the stream, not the track length. Only elapsed time is shown.
- Opening a track takes about 1 s, while ffmpeg starts on the Raspberry Pi.
  It is hidden during automatic track changes.
- If two consecutive tracks differ (mono / stereo, or quality changed in between), there is a short gap.
- Accessory: stop the music before running a game or a program that uses sound, the floppy
  or interrupts, and before changing resolution.
- Accessory: under TOS, moving to the next track requires the foreground program to give control
  back to GEM (desktop, GEM programs). Under a full-screen TOS program, the current track plays to the end,
  then the sound stops until you are back in GEM.

## Troubleshooting

- Create an empty `CEMPLAY.DBG` file next to the program (or at the root for the accessory),
  reproduce the problem, quit (or close the window), then collect `CEMPLAY.LOG`.

## Building

m68k-atari-mint cross compiler by Vincent Rivière (gcc 4.6.4) with gemlib:

```
make
```

Both files are built into `build/`.

The same `main.c` builds both versions: the accessory is compiled with `-DCEMP_ACC`.

Sources:
- `src/main.c`: GEM interface (program and accessory);
- `src/engine.c`: audio engine;
- `src/ce.c`: CosmosEx protocol;
- `src/hw.c`: ACSI, DMA sound, microwire, cache;
- `src/ymirq.S`: YM routine;
- `src/playlist.c`: playlist;
- `src/tags.c`: tag reading;
- `src/charset.c`: accent conversion to the Atari character set;
- `src/vis.c`: visualizer (VU meter, oscilloscope, FFT, waterfall);
- `src/lang.c`: French and English texts.

The precomputed tables (`src/vistab.inc`, `src/ymtab.inc`) are already in the repository: no need to regenerate them to build.
The scripts are provided to rebuild them (Python 3, no external module, on any system):
- `python3 tools/genvistab.py`: visualizer tables (sine, Hann window, logarithms);
- `python3 tools/genymtab.py ym2149_fixed_vol.h src/ymtab.inc`: YM table, from levels measured on a real ST
  (file `ym2149_fixed_vol.h` from the miniupnp/AtariST repository, `ym_digit` folder, data by Paulo Simoes).

## License

CEMPLAY: (c) 2026 - Atarinside.com. Distributed under the GNU GPL version 2 or (at your option) any later
version: see the `LICENSE` file. The YM table is derived from measurements by Paulo Simoes included in
the Hatari emulator, itself under GPL v2 or later.

`cosmosex/ffmpeg` is not CEMPLAY: it is FFmpeg 3.2.2 (https://ffmpeg.org), built for Raspbian with
`--enable-gpl`, hence under the GNU GPL. Its sources (`ffmpeg-3.2.2.tar.bz2`) are attached to the release,
and the build options are given above.

Credits: original idea, protocol and prototype by Thomas Bernard (nanard); ACSI code after Jookie (ce-atari);
YM routine after tIn / newline.
