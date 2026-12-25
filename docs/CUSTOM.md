# REEL-6: playable keys and custom pieces

REEL-6 (a working title) is a fork of AMB-1 by Charles Vestal. AMB-1's eight pieces are unchanged and sound the same.
Everything AMB-1's [manual](MANUAL.md) says about them still holds; this page covers what is new.

## The keys can play

Hold HOME and press EDIT. The keys change from **the scale** (AMB-1's way: a key adds or removes its note) to **play**.
Do it again to change back. The eight pieces start with the scale, the custom ones start with play, and both are remembered.

- In the eight pieces the keys play the layer whose page you opened last: Pad, Bells, Bass or Pulse.
- In a custom piece they play the selected loop's instrument.
- OCT- and OCT+ move the keys by an octave, up to two either way. How hard you strike a key counts.
- MIDI notes on channel 1 do the same as the keys.

## Custom pieces

![Six loops in a custom piece](img/reel6/loops.png)

Turn PRESETS past the eighth piece: Custom 1 to Custom 4. Each has six loops. A loop has its own instrument and its own
length in beats, so the loops drift against each other.

| Control | In a custom piece |
|---|---|
| ALGORITHM | Selects a loop. With HOME held: the mode |
| REC | Records the keys into the selected loop, over what is there. Again: stops |
| HOME + REC | Freeze (REC alone in the eight pieces) |
| HOME + OCT- | Undoes the last recording, clear or grow. Again: redoes it |
| HOME + OCT+ | Grows the loop: AMB-1 fills it, by Density |
| HOME + SAVE | Clears the loop |
| SAVE | Saves everything. Held for 1.5 s: this piece goes back to what was last saved |
| ENV: Loop | Level, Sound, Beats (1 to 64), Octave |
| ENV again: Envelope | Attack, Decay, Sustain, Release, with the shape drawn |
| ARP: Tone | Tone, Speed, Pan, Space |
| ARP again: Osc, Mix, Filter | The User sound, where the loop has one |
| LFO: Take | Evolve, Notes, Snap, Density |
| LFO again: LFO | Rate, Depth, Shape, Target, with the wave drawn |
| SEQ: Layers | AMB-1's own Pad, Bells, Bass and Pulse, under your loops. They start at 0 |

- **Sound:** keys (Rhodes, Piano, Organ, Voices), orchestra (Strings, Flute), pads (Velvet, Halo, Shimmer, Drone),
  struck (Pluck, Kalimba, Bell, Bowl), low and drums (Bass, Sub, Thump, Hats), nature (Chimes, Birds, Wind, Water), lo-fi
  (Vinyl, Hiss) and User 1 to 8. All are made as they play. A loop holds notes, not audio, so you can change
  its instrument after recording.
- **Envelope:** each loop has its own. Attack goes from 2 ms to 10 s, Decay from 20 ms to 20 s, Release from 10 ms to 20 s.
  With Sustain at 0 a held note dies away. A change is heard from the next note. Choosing another Sound loads that
  instrument's own envelope.
- **LFO:** each loop has its own, always turning, from 0.02 to 20 times a second. Depth 0 is off. Shapes: Sine, Tri, Square,
  Saw, Random (a new value each turn). Targets: Pitch (up to an octave each way), Filter (a low-pass that closes and opens),
  Level (tremolo) and Pan. It moves notes already sounding, the loop's and the keys'.
- **Speed:** the loop against the piece's tempo, anything from 0.010 to 8.000 times. The knob stops at 0.5, 1 and 2 on the way.
  Hold HOME and turn for steps of 0.001: two alike loops a hair apart drift slowly in and out of phase.
- **HOME held** gives any of the four knobs its smallest step a click, however fast you turn.
- **Tempo:** (HOME page) 1 to 120 beats a minute, one for the whole piece.
- **Space:** how much goes to the echo and the reverb.
- **Notes:** Follow moves the loop with the chords and keeps it in the scale. Fixed plays what you played.
- **Evolve:** at 0 the loop repeats exactly. Turned up, notes wander, rest and come home. What you recorded is never
  changed: turn it back to 0 and it is there. (Evolve on the HOME page is for AMB-1's own layers.)
- **Snap:** Off, 1/16, 1/8 or 1/4, as you record. Off keeps your own timing.

A loop holds 48 notes. Ten notes sound at once, across the loops and the keys; past that, the faintest gives way.
MIDI out: the keys on channel 4, the loops on channels 11 to 16.

## Building and installing it

`.github/workflows/build.yml` compiles it on GitHub, runs the tests and puts an install page at
`https://OWNER.github.io/REPOSITORY/install/`. The repository must be public (or on a paid plan), with
Settings > Pages > Source set to "GitHub Actions". The firmware file is also in each run's REEL-6-firmware download.

## The nature sounds

They sound as long as the note is held, and never the same twice. The note and Tone shape them:

| Sound | The note | Tone, low to high |
|---|---|---|
| Chimes | where the tubes lie; they are always notes of the scale | a tube now and then, to a stiff breeze |
| Birds | how high they sing | slow calls, to quick chatter |
| Wind | how high it blows | a rush, to a whistle |
| Water | the size of the drops | drips, a stream, rain |

## The pads and the lo-fi sounds

| Sound | What it is | Tone, low to high |
|---|---|---|
| Velvet | a warm pad with an octave under it, its filter breathing | dark, to open |
| Halo | an airy pad: pure harmonics swelling each in its own time | round, to glassy and breathy |
| Shimmer | grains one to three octaves over the note, fading over each other | octaves, to fifths and higher |
| Drone | the note an octave down and its fifth, under a wandering filter | a hum, to a buzz |
| Sub | a sine between 33 and 123 Hz, whatever is played | pure, to driven (heard on small speakers) |
| Vinyl | dust, pops and one scratch that returns 33 1/3 times a minute | a clean record, to a worn one |
| Hiss | tape hiss that flutters and drops out for a moment | dull, to bright |

HOME + OCT+ on Vinyl, Hiss or Drone makes one note as long as the loop, so it plays all the time.

## User sounds

![The Filter page of a User sound](img/reel6/user-filter.png)

Eight sounds of your own, shared by all custom pieces and saved with SAVE. Choose User 1 to 8 with Sound, then press ARP
again for each of three pages. Changes are heard at once, on notes already sounding too.

| Page | Knobs |
|---|---|
| Osc | Wave 1, Wave 2 (Sine, Tri, Saw, Square, Pulse), Tune 2 (24 semitones each way), Detune (up to half a semitone) |
| Mix | Balance (wave 1 to wave 2), FM (wave 2 bends wave 1), Noise, Drive |
| Filter | Cutoff, Reso, Sweep (where the filter starts from, up or down), Time (how long it takes to settle) |

- A User sound remembers the envelope you give it. Tone on the loop's own page opens or closes its filter for that loop.
- User 8 starts as a bare sine, for building from nothing. Every loop using a User sound changes with it.

## Not done yet

- It has not run on an FM-1. The CPU load there has not been measured.
- The package ID in `app/fm1.toml` (FM-1_66) is a guess at a free number.
- The words file and links for the screen reader are still AMB-1's.
