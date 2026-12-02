# ToneFigure

**A reference-matching plugin for your master bus (VST3, Windows 64-bit).**

Load a finished song you love the sound of, play your own mix, and ToneFigure shows you — on eight
vintage-style meters — how your mix's *tone* differs: brightness, punch, hits, width, warmth, room
and movement. Every meter tells you **which way to go** and **what to do** in plain English. One
**APPLY** button can also apply the safe fixes for you.

![ToneFigure](docs/screenshot.png)

---

## Contents

1. [Get the plugin (the easy way)](#1-get-the-plugin-the-easy-way)
2. [Build it yourself on Windows](#2-build-it-yourself-on-windows)
3. [Install it](#3-install-it)
4. [Using ToneFigure](#4-using-tonefigure)
5. [How to read the meters](#5-how-to-read-the-meters-no-jargon)
6. [The Apply section](#6-the-apply-section)
7. [Checking the plugin (VST3 validator and pluginval)](#7-checking-the-plugin-vst3-validator-and-pluginval)
8. [Troubleshooting](#8-troubleshooting)
9. [For developers](#9-for-developers)

---

## 1. Get the plugin (the easy way)

Every time the code changes, GitHub builds the Windows plugin automatically.

1. Open this repository on GitHub and click the **Actions** tab.
2. Click the newest run of **"Build Windows VST3"** that has a green tick.
3. Scroll down to **Artifacts** and download **ToneFigure-VST3-Windows-x64**.
4. Unzip it. Inside is a folder called **`ToneFigure.vst3`**. That is the plugin.
5. Jump to [Install it](#3-install-it).

(You need to be signed in to GitHub to download artifacts.)

---

## 2. Build it yourself on Windows

You only need to do the installs once.

### Step 1 — Install the tools

| Tool | Where to get it | What to pick during setup |
|---|---|---|
| **Visual Studio 2022 Community** (free) | https://visualstudio.microsoft.com/vs/community/ | Tick the **"Desktop development with C++"** workload, then Install. |
| **CMake** | https://cmake.org/download/ (choose the *Windows x64 Installer*) | Choose **"Add CMake to the system PATH for all users"**. |
| **Git** | https://git-scm.com/download/win | The default options are fine. |

Restart your computer after installing everything.

### Step 2 — Get the code

Either click **Code → Download ZIP** on GitHub and unzip it somewhere simple (for example
`C:\ToneFigure`), or with Git:

```bash
git clone https://github.com/jakehedley04-lab/tonefigure.git C:\ToneFigure
```

### Step 3 — Double-click `build.bat`

Open the folder and double-click **`build.bat`**. A black window opens and:

1. downloads the JUCE framework (first time only — this can take a few minutes),
2. builds the plugin (a few more minutes the first time),
3. copies the finished plugin to **`dist\ToneFigure.vst3`**.

When it says **Done!**, press any key to close the window.

> The plugin is built with the static Visual C++ runtime, so it works on other PCs without
> installing any extra "Visual C++ Redistributable".

---

## 3. Install it

1. Copy the whole **`ToneFigure.vst3`** folder into
   **`C:\Program Files\Common Files\VST3\`**
   (Windows will ask for administrator permission — click *Continue*.)
2. Open your DAW and let it rescan plugins:
   - **FL Studio:** Options → Manage plugins → *Find plugins*.
   - **Ableton Live:** Preferences → Plug-Ins → turn on *Use VST3 Plug-in System Folders* → *Rescan*.
   - **Reaper:** Options → Preferences → Plug-ins → VST → *Re-scan*.
   - **Cubase:** Studio → VST Plug-in Manager → *Rescan*.
   - **Studio One:** Options → Locations → VST Plug-ins → *Reset Blocklist* / restart.
3. ToneFigure appears under the manufacturer **ToneFigure**, category *Analyzer / EQ*.

---

## 4. Using ToneFigure

1. **Put ToneFigure on your master bus**, as the *last* plugin (after your limiter, so it hears
   exactly what you hear).
2. Click **LOAD REF** and choose a reference song (WAV, AIFF, FLAC or MP3). ToneFigure scans it
   once; a progress bar shows while it works. If the song is shorter than 5 seconds you'll see a warning.
3. *(Optional)* Set **SECTION START / SECTION END** to compare against just part of the reference
   — for example only the chorus. Drag the counters up/down, use the mouse wheel, or double-click
   to type a time like `1:05.5`. The reference is re-scanned automatically.
4. **Press play in your DAW.** ToneFigure listens to the last 10 seconds of your mix and updates
   every 0.3 seconds.
5. Read the meters (see the next section) and work down the **TO-DO** list at the bottom. The top
   item is the change that will make the biggest difference. Click an item to tick it off.
6. **CAPTURE** gives a more accurate reading: press it, play a whole section of your song (e.g.
   your chorus), then press it again. ToneFigure averages the whole captured section and holds
   the result. Press **LIVE** to go back to the rolling 10-second view.
7. **A/B REF** swaps your mix for the reference so you can compare by ear. The reference is
   automatically turned up or down to the same loudness as your mix (so you judge tone, not
   volume), follows your DAW's play position, and loops the chosen section.

Everything — the reference file, its section, the scan, every setting and your ticked to-do items —
is saved with your DAW project. If you move or delete the reference file, ToneFigure keeps the saved
scan (so the meters still work) and shows **"reference file not found"**; only A/B listening is
unavailable until you load the file again.

> **Loudness matching:** ToneFigure measures loudness the broadcast-standard way (LUFS) and makes
> every comparison as if both songs were equally loud. A louder song never looks "better". The
> MIX LUFS / REF LUFS / DIFF windows at the top show the two loudnesses and the difference.

---

## 5. How to read the meters (no jargon)

**Learn one meter and you can read them all:**

| What you see | What it means |
|---|---|
| **Black needle** | Where **your mix** is, right now. |
| **Brass triangle** | Where **the reference** is. |
| **Shaded band** around the triangle | "Close enough." |
| **Green MATCHED lamp** | Your needle is inside the shaded band. Leave it alone. |
| **Amber lamps** left and right | Which way to move. The lit one tells you the direction; the brighter it glows, the further you are off. |
| **Cream paper label** under the meter | One short instruction, e.g. *"Turn 250–500 Hz down about 2.5 dB."* |
| **Red APPROX stamp** | This meter is a best estimate (Warmth and Room). |

Hover over any meter for a short explanation. **Click a meter** to open a bigger view with the
exact numbers (your mix, the reference, the difference) and a full explanation. Click **CLOSE** to
return.

The big **OVERALL MATCH** meter in the centre combines everything into one score (0–100%).

### 1. Brightness / Fullness
Ten light columns, one for each part of the sound from deep bass (**SUB**) to sparkle (**AIR**).
The gold line in the middle means "same as the reference".
- A column **above** the line → your mix has **too much** there → turn that area **down**.
- A column **below** the line → **too little** → turn it **up**.
- Green columns are within 1 dB — fine.

The small round meter shows the overall balance: **DARKER ← → BRIGHTER**.

### 2. Punch
How much your song's volume jumps around: **LOOSE / JUMPY ← → SQUASHED / FLAT**. Squashed means
heavily compressed/limited (loud and flat); loose means lots of light and shade. The little
**JUMPS** needle underneath moves with the music, like the needle on a compressor.

### 3. Punch per area
The same idea, split into **LOWS, LOW-MIDS, HIGH-MIDS, HIGHS**. If one area is much looser than the
reference (for example the bass "jumps around"), compress just that area.

### 4. Hits
The needle **flicks up on every drum hit**. The faint red "ghost" needle shows how sharp the
reference's hits are. **SOFT HITS ← → SHARP HITS.** Too soft? Use a transient shaper (a tool that
makes hits pop) or a compressor with a slower attack. Too spiky? The opposite.

### 5. Width
The round green screen is a live picture of your stereo image: a **tall thin line = mono**, a
**wide blob = wide stereo**. The amber outline is the reference's typical shape. The four small
needles show **NARROW ← → WIDE** for lows, low-mids, high-mids and highs.
The **MONO SAFE** lamp is green when your mix still works on a single speaker (phones, clubs) and
**turns red** if parts of it would cancel out — usually too much stereo in the bass.

### 6. Warmth / Grit *(approximate)*
How dense, warm or gritty the mix sounds — like tape or valve saturation. **CLEAN ← → WARM / GRITTY.**
The little valve glows brighter the more saturated your mix sounds; the brass mark beside it shows
the reference.

### 7. Room *(approximate)*
How much reverb and space there is: **DRY ← → ROOMY / WET.** The small screen draws how each hit
fades away (green) against the reference's average fade (amber). If your green line stays high for
longer, your reverbs are longer or louder than the reference's.

### 8. Movement
A paper chart recorder draws your **bass level** over time. **Red ticks** mark kick drums. The
**amber line** shows how the reference's bass usually behaves around a kick — if it dips right
after each kick, the reference uses "sidechain" ducking (the bass gets out of the kick's way).
**STEADY ← → PUMPING.**

---

## 6. The Apply section

The meters are the main feature — you'll learn more by making the changes yourself. But if you want
a head start, **APPLY** adds the *safe* fixes on top of your mix:

| Control | What it does |
|---|---|
| **APPLY** | Turns the automatic fixes on (lamp lit) or off. When you switch it on, ToneFigure works out the fixes from the comparison at that moment. |
| **AMOUNT** | How strongly the fixes are applied (default **60%**). It never applies 100% on its own. |
| **EQ** | *Match EQ*: up to 10 gentle EQ bands (never more than ±6 dB each, nothing below 30 Hz or above 18 kHz). |
| **WIDTH** | Moves the stereo width of each area towards the reference (max ±30%). The bass is never made wider than the reference. |
| **COMP** | A gentle "glue" compressor (ratio 1.5:1–3:1, never more than 4 dB of reduction) — only switches on if the reference is more squashed than your mix. |
| **OUTPUT TRIM** | Final volume, ±12 dB. |
| **BYPASS** | Quickly hear before/after while keeping the fixes. |

The output volume is matched automatically, so pressing APPLY changes the tone, not the loudness.
After you apply, the meters and the Match % show the new result.

ToneFigure **never** automatically adds saturation, reverb, transient shaping or sidechain — those
appear as suggestions only, because they're creative decisions.

All of these are automatable parameters in your DAW (plus **A/B Listen**).

---

## 7. Checking the plugin (VST3 validator and pluginval)

The GitHub build already runs both checks on every change (see the *Actions* tab). To run them
yourself on Windows:

### Steinberg VST3 validator
Run these in *Developer PowerShell for VS 2022*, one at a time:

```bash
git clone --depth 1 --branch v3.7.14_build_55 --recursive --shallow-submodules https://github.com/steinbergmedia/vst3sdk.git
```

```bash
cmake -S vst3sdk -B vst3build -G "Visual Studio 17 2022" -A x64 -DSMTG_ENABLE_VSTGUI_SUPPORT=OFF -DSMTG_ENABLE_VST3_PLUGIN_EXAMPLES=OFF -DSMTG_ENABLE_VST3_HOSTING_EXAMPLES=OFF
```

```bash
cmake --build vst3build --config Release --target validator
```

```bash
vst3build\bin\Release\validator.exe "C:\Program Files\Common Files\VST3\ToneFigure.vst3"
```

It ends with a summary line; there should be **0 failed** tests.

### pluginval
1. Download `pluginval_Windows.zip` from https://github.com/Tracktion/pluginval/releases and unzip it.
2. Either open `pluginval.exe`, click *Options → Strictness level 5* (or higher), drag
   `ToneFigure.vst3` onto the window and click **Test**, or run:

```bash
pluginval.exe --strictness-level 5 --validate "C:\Program Files\Common Files\VST3\ToneFigure.vst3"
```

---

## 8. Troubleshooting

| Problem | Fix |
|---|---|
| `build.bat` says CMake or Git was not found | Re-install it and choose the "add to PATH" option, then restart Windows. |
| `build.bat` says configuration failed | Open the *Visual Studio Installer* → *Modify* → make sure **Desktop development with C++** is ticked. |
| DAW doesn't show ToneFigure | Check the folder is exactly `C:\Program Files\Common Files\VST3\ToneFigure.vst3` and rescan. |
| Meters don't move | Press play — ToneFigure needs a few seconds of your mix. Make sure it's on the master bus. |
| "Reference file not found" | The file was moved/renamed. The saved scan still works; click LOAD REF to load it again for A/B. |
| Readings jump around | Use **CAPTURE** over a whole chorus for a steadier, more accurate reading. |

---

## 9. For developers

### Project layout

```
CMakeLists.txt           JUCE 8 (FetchContent), VST3 only, static MSVC runtime
build.bat                one-click Windows build -> dist/ToneFigure.vst3
Source/
  PluginProcessor.*      parameters, real-time audio path, state save/restore
  Common/                Biquad + K-weighting + 4-band Linkwitz-Riley crossover, lock-free TripleBuffer
  Analysis/              everything that measures and compares (no UI code)
    StreamingAnalyser    turns audio into features (100 ms blocks, ~10 ms hops, 8192-pt FFT frames)
    Aggregator           features -> Fingerprint (LUFS/LRA, spectrum, onsets, decay, kick pumping...)
    Comparison           two fingerprints -> meter positions, Match %, plain-English suggestions
    FixFitter            fits Match EQ / width / glue-comp settings for Apply
    AnalysisEngine       background analysis thread, lock-free FIFO from the audio thread
    ReferenceLoader      background decode (WAV/AIFF/FLAC/MP3), resample, scan
  DSP/                   the Apply chain (Match EQ, M/S width per band, glue comp, auto gain) + A/B player
  UI/                    LookAndFeel, VUMeter, LinearMeter, BandColumns, Scope, ChartRecorder,
                         TubeGlow, Lamp, TapeLabel, module views, focus view, to-do list, editor
Tests/
  AnalysisTests.cpp      offline checks of the analysis + DSP on synthetic audio
  PluginHarness.cpp      host-style checks of the real processor + editor (rates, blocks, state, A/B, UI snapshots)
```

### Threads

* **Audio thread** — runs the Apply chain, copies the result into a lock-free FIFO, swaps in the
  reference for A/B. No allocation, no locks, no file I/O.
* **Analysis thread** — drains the FIFO every 10 ms through the streaming analyser (every sample
  is processed once), and every 300 ms aggregates the last 10 s (or the capture) into a fingerprint,
  compares, and publishes a snapshot through a lock-free triple buffer.
* **Loader thread** — decodes, resamples and scans the reference once; the result is cached.
* **UI** — a 30 fps timer reads the latest snapshot; static artwork is cached as images at the
  screen's real pixel density and only redrawn on resize. Nothing animates while the window is closed.

Latency is zero (all filters are minimum-phase IIR). The audio thread uses about 0.7% of one CPU
core at 48 kHz with Apply on (measured by the test harness).

### Building and running the tests (any OS)

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DTONEFIGURE_BUILD_TESTS=ON
```

```bash
cmake --build build --target ToneFigureTests ToneFigureHarness
```

```bash
build/ToneFigureTests_artefacts/Release/ToneFigureTests
```

The harness opens the editor, so on Linux run it under a display (e.g. `xvfb-run` with a window
manager); it writes UI screenshots into the folder you pass it.

### Notes

* Plugin codes: manufacturer `Tnfg`, plugin `Tfg1`.
* The look is an original design inspired by 1960s–70s studio hardware; all graphics are drawn
  with JUCE vector graphics — no images or third-party artwork.
* MP3 decoding uses JUCE's built-in decoder (`JUCE_USE_MP3AUDIOFORMAT=1`).
