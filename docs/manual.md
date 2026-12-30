# How to use the SEQTRAK display

[Back to the main page](../README.md)

The pictures come from the program itself, connected to a simulated SEQTRAK.

- [The main screen](#the-main-screen)
- [Which key selects which sounds](#which-key-selects-which-sounds)
- [Changing the type of a drum track](#changing-the-type-of-a-drum-track)
- [Editing: the basics](#editing-the-basics)
- [Editing a DX sound](#editing-a-dx-sound)
- [Editing a synth sound](#editing-a-synth-sound)
- [Saving a sound](#saving-a-sound)

## The main screen

![Six pages for synth, DX and sampler tracks](images/play.png)

- **Top:** the track, whether the SEQTRAK is playing, the tempo, the name of the sound and the volume of the track.
- **Middle:** a drawing of the current page. The small squares show which page it is.
- **Bottom:** what the four Sound Design knobs change on this page, and their values.

The page follows the Page button on the SEQTRAK. Tap the left or right half of the lower part to look at another page; that
changes the display only. Cutoff shows LP (low-pass) left of the middle and HP (high-pass) right of it, because the
SEQTRAK's knob does both.

![Waiting for a connection, and a muted track](images/connect-mute.png)

A crossed speaker in place of "Vol", with a grey bar, means that the active track is muted. On the SAMPLER it also appears
when only the current sample is. It follows within about half a second. Solo is not shown.

## Which key selects which sounds

![The sound categories for synth, drum and sampler tracks](images/category-map.png)

Tap the top of the screen (the sound or the volume) to see which drum key selects which category while you hold the sound
knob. The current category is highlighted. Tap again to close it, or wait ten seconds.

The map can also open by itself while you hold the sound knob. The display learns this once: hold the sound knob and press
the drum key of another category. It remembers this when switched off. Yamaha does not document what the SEQTRAK sends at
that moment, so this may not work on yours; tapping always does.

## Changing the type of a drum track

![Choosing SYNTH for the KICK track](images/track-type.png)

Each of the seven drum tracks can be a drum, a drum kit or a synth track (SEQTRAK OS 2.00 or later).

> **This erases the patterns on that track and replaces its sound. UNDO cannot bring them back.** Save your project first.

1. Stop playback.
2. Tap the name of the track at the top left.
3. Tap DRUM, DRUM KIT or SYNTH, then CHANGE.

What you see afterwards is the type that the SEQTRAK reports. If it refuses, the screen says why; the wording of those
reasons comes from Yamaha's app and has not been checked against a real refusal.

Without the display: hold the knob of the drum track, then hold drum key 9 (drum), 10 (kit) or 11 (synth) for five seconds.

## Editing: the basics

EDIT appears at the top on the DX track, on SYNTH 1 and 2, and on drum tracks that hold a synth sound.

- Tap a value, then drag the slider or use **-** and **+**. Hold them to go on.
- The line under a value: **green**, the SEQTRAK took it; **red**, it kept its own.
- Tap the title of the page to see all pages. Tap the left or right half of the drawing for the previous or next one.
- **UNDO** goes back to the values from when you tapped EDIT. Each synth track and the DX track keep their own; the drum tracks share one.
- **DONE** closes the editor and keeps the changes. They are lost when you load another sound, unless you SAVE.

## Editing a DX sound

![The DX editor: level, envelope and algorithm](images/dx-editor.png)

OP1 to OP4 choose an operator, ALL the settings of the whole sound.

| | Pages |
|---|---|
| OP1 to OP4 | Level, Pitch, Env rates, Env levels, Keyboard (louder or softer to the left and right), Switches |
| ALL | Algorithm and pitch bend, LFO, pitch envelope rates, pitch envelope levels |

In the drawing of the algorithm, you hear the square operators; the round ones shape the one to their right. The drawings
show the idea, not exact times or levels.

## Editing a synth sound

![The synth editor: waveform, filter and the list of pages](images/synth-editor.png)

A sound has up to eight layers, each with its own waveform. 1 to 8 choose a layer; one that is off is only an outline. ALL
holds the settings of the whole sound. The display reads a layer when you open it, so its last values can take a second or
two to appear.

**Pages of a layer**

| Page | What it sets |
|---|---|
| Layer | on or off, level, pan, how much the level follows how hard you play |
| Wave | one of 2024 waveforms; when the layer plays (always, on legato notes, at key off, in turn, at random); delay; random pan |
| Tuning | semitones, fine tuning, and how pitch follows key, chance and velocity |
| Filter, Filter 2 | type, cutoff, resonance, envelope; high-pass cutoff for the LP+HP types, gain, cutoff by key |
| Amp, filter and pitch envelope | a page for times and a page for levels, each |
| Layer LFO, LFO depth | shape, speed, and how much it moves pitch, filter and level |
| EQ | type, frequencies and gain |
| Range | which keys and velocities the layer plays on |

A sample of your own from the app is shown, but its number cannot be changed here.

**Pages of ALL**

Amp envelope and filter envelope (added to what each layer has), Sound LFO, LFO start, and LFO moves: what the sound's LFO
changes, and how much. "Effect" there means that it moves a setting of an effect. This editor can only choose Level, Pitch,
Cutoff, Reso and Pan; UNDO brings the old choice back.

## Saving a sound

![SAVE appears, the sound is saved, and the reminder to stop playing](images/save.png)

SAVE appears at the top once you change a sound, in the editor or with the SEQTRAK's knobs. It works on drum, synth and DX
tracks, not on kits or the SAMPLER. Track volume and pan do not count as changes.

1. Stop playback.
2. Tap SAVE.
3. Find the new sound under FAVORITE: hold the sound knob and press drum key 16.

It asks the SEQTRAK to save a new user sound. Yamaha does not document this command, but it works on a real SEQTRAK.

- Loading another sound or project drops changes that you have not saved.
- Changes made before the display connected are not noticed.
- If saving fails, do it by hand: hold ALL and press Sound Design knob 1.
