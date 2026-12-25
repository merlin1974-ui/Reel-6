# REEL-6 for the M-VAVE FM-1

REEL-6 is a fork of [AMB-1](https://github.com/charlesvestal/fm1-amb), Charles Vestal's generative ambient machine for the
M-VAVE FM-1. It keeps AMB-1's eight pieces as they are and adds keys you can play, tape loops you make yourself, 18 more
sounds, and a designer for eight of your own. The changes are by Matt Franck. It is experimental firmware.

- **Try it in your browser** (no FM-1 needed): <https://merlin1974-ui.github.io/Reel-6/emu/>
- **Install it** (Chrome or Edge, with the FM-1 plugged in): <https://merlin1974-ui.github.io/Reel-6/install/>
- **Read how the new parts work**: [docs/CUSTOM.md](docs/CUSTOM.md). For the eight original pieces, see [AMB-1's manual](docs/MANUAL.md).

Installing it is at your own risk. The install page can also put M-VAVE's own firmware back.

**Back up first.** REEL-6 can't read projects saved by other firmwares, AMB-1 included, and saving in REEL-6 may overwrite them
on the FM-1. The same can happen to REEL-6's projects when you install something else.

Releases are on the [releases page](https://github.com/merlin1974-ui/Reel-6/releases). Each `.fwsc` there is built and signed on
GitHub from the tagged source.

![A custom piece: six tape loops, each with its own instrument and length](docs/img/reel6/loops.png)

## What is different from AMB-1

| | AMB-1 | REEL-6 |
|---|---|---|
| Pieces | Eight | The same eight, and four custom ones |
| Keys | Choose the scale | Choose the scale, or play notes with velocity |
| Loops | The bells', made by the machine | Six more in each custom piece: recorded by you or grown by the machine |
| Sounds | Fixed to each layer | 32 to choose from for each loop, eight of them your own |
| Envelope and LFO | None to set | One of each for every loop |
| Tempo | 30 to 120 | 1 to 120, and each loop from 0.010 to 8 times that |
| Screen | Warm colors | Gray and blue |

| AMB-1 | REEL-6 |
|---|---|
| <img src="docs/img/screen-garden.png" width="320" alt="AMB-1's Garden page in its original warm colors"> | <img src="docs/img/reel6/garden.png" width="320" alt="The same Garden page in REEL-6's gray and blue"> |

## The new features

### Keys that play

Hold HOME and press EDIT, and the keys play notes instead of choosing the scale. This works in every piece, with the sound of
the layer or loop you have open.

<img src="docs/img/reel6/keys-play.png" width="320" alt="The Garden page with 'keys play' shown at the top left">

### Your own tape loops

Turn PRESETS past the eighth piece to Custom 1 to 4. ALGORITHM selects one of the six loops. REC records the keys into it,
over what is already there. HOME + OCT+ has the machine fill it, HOME + OCT- undoes, and HOME + SAVE clears.

| Six loops running | Recording into loop 1 |
|---|---|
| ![Six loops drawn as strips of tape with their notes and playheads](docs/img/reel6/loops.png) | ![The same page while recording, with a red REC light and playhead](docs/img/reel6/recording.png) |

### 32 sounds, all synthesized

On the ENV page, KNOB 2 goes through them by kind. None is a recording: each is computed as it plays.

| Kind | Sounds |
|---|---|
| Keys | Rhodes, Piano, Organ, Voices |
| Orchestra | Strings, Flute |
| Pads | Velvet, Halo, Shimmer, Drone |
| Struck | Pluck, Kalimba, Bell, Bowl |
| Low and drums | Bass, Sub, Thump, Hats |
| Nature | Chimes, Birds, Wind, Water |
| Lo-fi | Vinyl, Hiss |
| Yours | User 1 to 8 |

<img src="docs/img/reel6/sounds-nature.png" width="320" alt="The Loop page with the Chimes sound chosen from the Nature group">

### An envelope and an LFO for each loop

Press ENV a second time for attack, decay, sustain and release. Press LFO a second time for the loop's LFO, which can move
its pitch, filter, level or pan.

| Envelope | LFO |
|---|---|
| ![The Envelope page with its shape drawn](docs/img/reel6/envelope.png) | ![The LFO page with a sine wave aimed at the filter](docs/img/reel6/lfo.png) |

### Any speed

On the ARP page, KNOB 2 runs one loop at anything from 0.010 to 8 times the tempo. Hold HOME while turning any knob for its
finest steps.

<img src="docs/img/reel6/speed.png" width="320" alt="The Tone page with a loop's speed set to 0.774 times the tempo">

### A sound designer

Choose User 1 to 8, then press ARP again for its three pages: two oscillators, the mix with FM, noise and drive, and a
filter with a sweep. The screen draws the waveform and the filter as you turn.

| Osc | Mix | Filter |
|---|---|---|
| ![The Osc page with a saw wave](docs/img/reel6/user-osc.png) | ![The Mix page with FM bending the wave](docs/img/reel6/user-mix.png) | ![The Filter page with its curve and where the sweep starts](docs/img/reel6/user-filter.png) |

## What has been tested

The 0.7 release was tested on a real FM-1: installed over the official V15 and over another custom firmware, and left again for
another one. An install interrupted by unplugging the cable resumed after plugging it back in. Its CPU load there has not been measured. The screenshots here come from the simulator, which runs the firmware's own code. The other open points are at the end of
[docs/CUSTOM.md](docs/CUSTOM.md).

## Building and testing

Each push to `main` builds the firmware on GitHub, tests it and updates the install page
([build.yml](.github/workflows/build.yml)). A tag such as `v0.7` makes a signed release
([release.yml](.github/workflows/release.yml)). REEL-6 is an app on [fm1-base](https://github.com/charlesvestal/fm1-base), a git
submodule in `base/`: clone with `--recursive`, and see
[BUILDING.md](BUILDING.md) for the toolchain:

```
sh tests/run_tests.sh     # the instrument, the app in a simulator, the web builds
./build.sh                # app/build/reel.fwsc
```

## Credits

REEL-6 is a modified version of [AMB-1](https://github.com/charlesvestal/fm1-amb) by Charles Vestal, starting from
[this commit](https://github.com/charlesvestal/fm1-amb/commit/b552bd0b62843894b737e43c90c63b323fb409ca). The instrument, its eight pieces and
its effects are his work. The rest of this section is AMB-1's own.

The idea comes from Brian Eno's generative music: *Music for Airports*' tape loops of unequal
length, and the echo chain of *Discreet Music*. The reverb is Jon Dattorro's plate ("Effect Design,
Part 1", JAES 1997), as in [FoMni-1](https://github.com/charlesvestal/fm1-fomni); the Euclidean
rhythms are Godfried Toussaint's reading of Bjorklund's algorithm. AMB-1 is built on
[fm1-base](https://github.com/charlesvestal/fm1-base) and [felucca-bsp](https://github.com/hugelton/felucca-bsp),
from [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita (Hügelton Instruments). The idea of running
FM-1 firmware in the browser comes from [Groove OS](https://www.groove-os.com/). MPL-2.0 (AMB-1 0.9 and earlier:
GPL-3.0-only); see [LICENSING.md](LICENSING.md).

M-VAVE and FM-1 are trademarks of their owners. Neither AMB-1 nor REEL-6 is affiliated with M-VAVE, Brian Eno or
Hügelton Instruments.
