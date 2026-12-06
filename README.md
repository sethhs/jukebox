<p align="center">
  <img src="docs/banner.png" alt="Jukebox" width="100%">
</p>

<p align="center">
  <a href="../../releases/latest"><img src="https://img.shields.io/badge/download-latest-D42A1F?style=for-the-badge&logo=windows&logoColor=white" alt="Download latest"></a>
  <img src="https://img.shields.io/badge/FL%20Studio-VST3-1A1A1A?style=for-the-badge" alt="FL Studio VST3">
  <img src="https://img.shields.io/badge/windows-10%20%7C%2011-1A1A1A?style=for-the-badge" alt="Windows 10 | 11">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-AGPL--3.0-1A1A1A?style=for-the-badge" alt="AGPL-3.0 license"></a>
</p>

<p align="center">
  <b>Minecraft Jukebox VST3 Instrument for FL Studio.</b><br>
  Drop in a disc, click once, and drag the whole song straight into your project.
</p>

<p align="center">
  <img src="docs/screenshot.png" alt="Jukebox in FL Studio" width="640">
</p>

## Features

- **One click, one song.** **GENERATE SONG** writes a whole 2 to 5 minute piece: it starts slow, builds to a peak and winds down.
- **18 discs, 18 sounds.** Each disc has its own instruments and character, from music-box lullabies and warm keys to analog synths, strings and a broken record.
- **No disc? It picks one.** With the jukebox empty, a song gets a random disc, and that disc shows at the top right. Hover it to see its name.
- **Straight into FL Studio.** Drag **DRAG SONG** onto the playlist or a channel, or write the song into the piano roll with the **Jukebox song** script.
- **Follows your playing.** Hold a chord and it plays a piece around it. The next song uses the key you played in and your last few notes as its hook.
- **Redstone.** Some songs pull the lever for a few bars, and the sound pulses with the beat.

## Download

Grab `jukebox-installer-v1.0.0-win-x64.exe` from the [latest release](../../releases/latest), close FL Studio and run it.

Then in FL Studio go to **Options → Manage plugins → Find installed plugins**, and add **Jukebox** as a channel instrument.

Updating? Just run the new installer. It deletes the old copy and installs the new one, and your songs are kept.

> [!NOTE]
> The installer isn't code-signed, so Windows may show **"Windows protected your PC"** the first time. Click **More info**, then **Run anyway**.

The installer also adds **Jukebox** to the Start menu: a standalone version that runs without FL Studio.

**Requirements:** Windows 10 or 11 (64-bit) and FL Studio 20 or later (any VST3 host works).

## How to use

1. Add **Jukebox** as an instrument and open it.
2. Click a disc on the shelf to drop it in the jukebox, or leave it empty and let the song pick one.
3. Click **GENERATE SONG**. The song's key, length and tempo show under the buttons.
4. Press play in FL Studio. The song plays from its start, at the project's tempo.
5. Drag **DRAG SONG** onto the playlist to keep it as MIDI, or click it to open the folder of every song you've made.

### Write it into the piano roll

Every song is also saved as an FL Studio piano roll script.

- Open the Jukebox channel's piano roll and pick **Scripts → Jukebox song**.
- It replaces the piano roll's notes with the last song, each part in its own note colour.
- The jukebox hears that it's a written song and plays it as written, so you can edit it.

## Where things go

| What | Where |
| --- | --- |
| The plugin | `C:\Program Files\Common Files\VST3\Jukebox.vst3` |
| Your songs (.mid) | `Documents\Jukebox` |
| The standalone app, uninstaller and licence notices | `C:\Program Files\Jukebox` |
| The piano roll script | `Documents\Image-Line\FL Studio\Settings\Piano roll scripts\Jukebox song.pyscript` |

## FAQ

<details>
<summary><b>Why does the song sound slow or rushed?</b></summary>
<br>
Songs follow the project's tempo. Above 110 BPM they play half-time, so a fast project still gets a calm song. The script's dialog tells you the tempo the song was written at.
</details>

<details>
<summary><b>Can I use the songs in my own music?</b></summary>
<br>
Yes. The songs are generated from scratch, and they're yours. Nothing from other songs is copied.
</details>

<details>
<summary><b>Does it work in other DAWs?</b></summary>
<br>
It's a normal VST3 instrument, so it loads in any VST3 host. The piano roll script is FL Studio only, and dragging the song in is only tested in FL Studio.
</details>

<details>
<summary><b>How do I uninstall it?</b></summary>
<br>
Windows Settings → Apps → Jukebox, or Start menu → Jukebox → Uninstall Jukebox. Running the installer again also lets you uninstall. Your songs in <code>Documents\Jukebox</code> are kept.
</details>

## Build from source

Needs Visual Studio 2022 (C++ workload) and CMake 3.22+. JUCE 8.0.4 downloads on its own.

```powershell
cmake -B build
cmake --build build --config Release --target Jukebox_VST3 Jukebox_Standalone
```

To build the installer, install [Inno Setup 6](https://jrsoftware.org/isinfo.php) and run `installer\build.ps1`. It writes `installer\Output\jukebox-installer-v<version>-win-x64.exe`.

<details>
<summary><b>What's in the repo</b></summary>
<br>

| File | What it holds |
| --- | --- |
| `source/song.h` | The song writer: form, chords, melody, arpeggios, bass and redstone |
| `source/plugin_processor.cpp` | The instruments, the disc effects, the redstone gate and saving songs |
| `source/plugin_editor.cpp` | The jukebox, the disc shelf and the panel |
| `source/disc_styles.h` | Each disc's sound and the instruments it plays |
| `source/learned_style.h` | Chord and melody statistics the song writer draws from |
| `source/sprites.h` | The disc, note and lever pixel art |
| `assets/` | The jukebox block textures |
| `docs/` | The banner and screenshot in this README |
| `installer/jukebox.iss` | The installer |
| `installer/THIRD-PARTY.txt` | Credits for JUCE and the Minecraft textures, installed with the plugin |
| `installer/build.ps1` | Builds the plugin and the installer |

</details>

## License

[AGPL-3.0](LICENSE), because Jukebox is built on [JUCE](https://juce.com).

<sub>Jukebox isn't affiliated with or endorsed by Mojang, Microsoft or Image-Line. Minecraft and its textures belong to Mojang Synergies AB.</sub>
