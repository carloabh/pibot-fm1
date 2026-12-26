# πbot

**A chord and song sketchpad for the M-VAVE FM-1.** Build a progression section by section, put drums and bass under it,
play a melody on top, and keep the idea before it gets away.

<p>
  <img src="pibot/docs/manual/02-home-tocando.png" width="240" alt="HOME: the song as a list of parts, playing">
  <img src="pibot/docs/manual/16-seq.png" width="240" alt="SEQ: a section and its chords">
  <img src="pibot/docs/manual/08-pivote.png" width="240" alt="HOME, pivot: the bridge between two keys">
</p>

πbot is by **CCMUTE** (Carlo Alarcón). It is a fork of [Skiff](https://github.com/illuminus5/skiff) by illuminus5, itself
built on [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita, Hügelton Instruments: the sound engines, the
effects and the update system are theirs; the song model, the screens and the way it plays are πbot's. It is not Skiff
or Felucca and their authors don't support it, so please don't report πbot's bugs to them.

**[Try it in your browser](https://carloabh.github.io/pibot-fm1/pibot/)**: the firmware itself on a drawn FM-1.

## What it does

- **Chords by degree.** The white keys are the chords of the key, the black keys their colours (7, 9, sus, inversions,
  open voicing, sustain). A section can be moved to another key without rewriting it.
- **Songs in sections.** Up to 12 sections of 16 chords, arranged in up to 24 parts, each with its own key, mode and
  number of passes, in 4/4, 3/4 or 6/8.
- **Bridges between keys.** When two parts are in different keys, πbot writes the way across: a pivot chord, a
  dominant, a ii–V or a pedal.
- **Eight ways to play a chord** (block, strum, arpeggio, rhythms) and eight bass lines that follow the chords.
- **Drums by style**, with variations and energy per part.
- **A melody loop** recorded over the song, which follows its key changes.
- **A mixer, effects, envelopes and two LFOs**, and 8 places to save songs.
- **USB audio and MIDI out**, to record into a DAW: chords on channel 1, melody 2, bass 3, drums 4, loop 5.

## Install

Custom firmware, at your own risk. It runs on the FM-1 only, not on the SMK-37.

**Before you install:**

- **Back up what is on your FM-1.** πbot can't read other firmwares' songs, projects or samples, and it saves its own
  songs in the same memory, so they can be overwritten.
- Charge the FM-1 and use a USB cable that carries data.

Then download `pibot-1.0.fwsc` from the [releases](https://github.com/carloabh/pibot-fm1/releases) and, with Python 3 and
this repository's `tools/` folder:

```
pip install mido python-rtmidi
python tools/fm1_install.py pibot-1.0.fwsc
```

Don't unplug it while it writes. If it does get cut off, the FM-1 waits in update mode: plug it in and run the same
command again.

**To leave πbot**, install another firmware the usual way, or the official one with M-VAVE's own updater.

## Good to know

- The screens are in English. The [full manual](pibot/docs/MANUAL.md) is in Spanish, with a picture of every screen.
- The battery percentage (shown below 50 %) is an estimate from the voltage.
- Songs live on the FM-1: there is no backup to a computer yet. Don't use the Skiff Editor's backup or restore with
  πbot; it doesn't know πbot's songs.
- The FM-1 plugs in as a USB device named "Felucca".

## Source, licence and credits

The complete source is in this repository: πbot's own code is in [`pibot/`](pibot/), on top of Skiff's tree. To build it,
see Skiff's [BUILDING.md](BUILDING.md) and run `PIBOT=1 ./build.sh`. Skiff's own README is kept as [SKIFF.md](SKIFF.md).

πbot is free software under the [GPL-3.0](LICENSE). [LICENSING.md](LICENSING.md) lists everything it includes. Its sounds:

- acoustic instruments from VSCO-2 Community Edition and VCSL by Versilian Studios (CC0);
- drum sounds synthesised by Felucca's tools, by Hügelton Instruments (GPL-3.0);
- two drum loops from Skiff, by illuminus5, generated with the YuE2 AI music model (GPL-3.0; how they were made:
  [ATTRIBUTION.txt](assets/breaks/ATTRIBUTION.txt)).

The Metal FM sound was inspired by the brass of [JAZZY](https://github.com/jazzyrhythmer/jazzy), by Jazzy Rhythmer.

### Thanks

πbot was made with the help of thousands of years of culture and knowledge created by people of many different origins.
That knowledge was used without permission to feed artificial intelligence models that now make this kind of tool
possible. Thank you to all of them, living and dead.

*πbot se hizo con ayuda de miles de años de cultura y conocimiento generado por personas de distintos orígenes. Ese
conocimiento fue usado sin permiso para alimentar modelos de inteligencia artificial que ahora hacen posible este tipo
de herramientas. Gracias a todas las personas, vivas y muertas.*

M-VAVE and FM-1 are trademarks of their owners. πbot is not affiliated with or endorsed by them.
