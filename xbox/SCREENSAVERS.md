# Screensavers on the original Xbox

Open **Settings → Interface → Screensaver → Screensaver mode**. Choose an effect and select **Preview**, or set **Wait time** and leave the dashboard idle. A controller button wakes a graphical effect and returns to the previous screen.

The **Gameplay previews** screensaver keeps clip audio muted even when Games wall thumbnails play sound. From Home it opens the all-games wall. From a filtered Games wall it uses the games already displayed. Left and Right change clips, A uses the normal game launcher, Y shows the game on the wall, and B returns. The same browser remains accessible in the Games side menu.

## Idle screensavers and music

Omega calls the idle setting **Screensaver mode**. For music playback, its English (UK) interface uses **Visualisation** and **Switch to visualisation on playback**. [Omega interface strings](../addons/resource.language.en_gb/resources/strings.po) Omega has a separate **Disable screensaver when playing audio** setting. Active video playback inhibits idle activation. MilkDrop and MilkDrop 2 are music visualizations. The XODK package includes 42 classic MilkDrop presets through projectM: three authored for this port and 39 community presets. MilkDrop 2 and MilkDrop 3 shader presets remain outside this implementation, because the NV2A has no programmable pixel shaders for them. [Omega power handling](port/xbmc/application/ApplicationPowerHandling.cpp) · [Kodi screensaver settings](https://kodi.wiki/view/Settings/Interface/Screensaver) · [MilkDrop](https://github.com/xbmc/visualization.milkdrop) · [MilkDrop 2](https://github.com/xbmc/visualization.milkdrop2)

### Play an MP3 with Stereo levels

Choose **Settings → Player → Music → Visualisation → Stereo levels**, then enable **Settings → Media → Music → Switch to visualisation on playback**. Open **Listen** on Home and select an MP3. The upper bar follows the left channel and the lower bar follows the right. Back returns to browsing while the song continues. Turn off the automatic switch to stay in the browser when starting a song. The phone dashboard also has a Listen section. Select a track there to play it on the Xbox. During playback, choose **Show on TV** to open the Xbox now-playing screen.

To play an album, open an M3U playlist containing one MP3 path per line. The entries can point to files on the Xbox or to MP3 URLs on a LAN HTTP server that supplies the file length and supports byte ranges. Playback advances to the next track when the current one finishes.

### Now playing controls

A hint row at the bottom of Now playing names the buttons. It shows for four seconds when the screen opens and after any button, then fades so the picture stays clean. While the song details are up it sits above the progress bar.

| Button | Action |
|---|---|
| A | Pause or play |
| B or Back | Return to browsing. The song keeps playing. |
| Y | Change the look: the selected visualisation (MilkDrop or Stereo levels), the album art with the title, or a blank screen. Omega remembers the choice. |
| Left / Right | Previous or next song |
| Up / Down | Previous or next MilkDrop preset |
| White | Open the MilkDrop presets as a filmstrip of thumbnails |
| Black | Song details |
| Right stick up / down | Volume |

In the filmstrip, Left and Right move between presets and the visualisation behind the strip switches to the highlighted one. A keeps it. B returns to the preset that was playing and to automatic changes if they were on. The first tile, **Shuffle**, turns automatic changes back on. The thumbnails were captured on a 128 MiB Xbox while an upbeat MP3 played, so a dark thumbnail usually means the preset reacts strongly to the music. [Thumbnails](port/addons/visualization.xbox.projectm/thumbs)

When music is playing and the Xbox is left alone for the screensaver wait time, Omega opens Now playing in the chosen look instead of a screensaver. This happens even with **Disable screensaver when playing audio** on, which still keeps the screensaver itself off. A screensaver mode of **None** turns both off.

**Stereo levels** is built into the Xbox player. The port reads MP3 files with dr_mp3 and sends stereo PCM to SDL. The meters use the same samples delivered to the audio device. [Xbox decoder](port/xbmc/cores/XboxMusic.cpp) · [Credits](LICENSE-CREDITS.md#local-music-playback)

### Physical music visualisation checks

A 128 MiB Xbox played a 48-second stereo MP3 fixture. Its successive six-second sections included left-only, right-only, both channels and silence. A Cam Link recorded the picture and both HDMI audio channels. The upper meter lit for left-only audio, the lower for right-only, and both for stereo. Pause cleared both bars and silenced the output. Resume restored the bars and sound. During encoded silence both bars cleared. Back returned to browsing while the track continued. With automatic switching off, playback stayed at Home. With the visualisation set to None, forcing the music screen showed neither bar during the loud stereo section.

For the navigation-sound check, five alternating Down/Up commands were sent during the same silent passage. With **Only when playback stopped** selected, all five stayed silent. With **Always** selected, all five produced a click in the HDMI recording. Both runs used the same fixture, decoder and sound pack. The idle-only run also produced cursor sounds after the player stopped.

## Effects and source credits

The Xbox adaptations render into a 480 × 270 surface and scale it for display. The renderer requests a new frame after at least 33 ms. This interval is a scheduling target. Desktop shader quality, add-on-specific settings and a measured hardware frame rate are outside the verification below.

The following Omega sources credit Team Kodi and the original authors listed in each implementation. The source links are pinned to the revisions reviewed. All twelve adaptations carry GPL-2.0-or-later notices. [Xbox effects source](port/xbmc/windows/savers)

| Effect | Xbox adaptation | Upstream source and license |
|---|---|---|
| Asteroids | Ship AI, asteroid and bullet simulation with line rendering. | [Source](https://github.com/xbmc/screensaver.asteroids/tree/309afa135b55e3cbe4e43e4921a33958b8982dc9/src) · [License](https://github.com/xbmc/screensaver.asteroids/blob/309afa135b55e3cbe4e43e4921a33958b8982dc9/LICENSE.md) |
| AsterWave | Water-field tension and damping, drawn as a shaded ripple grid. | [Source](https://github.com/xbmc/screensaver.asterwave/tree/9734826e460913693f48fb70d51ebc21e81a9e4a/src) · [License](https://github.com/xbmc/screensaver.asterwave/blob/9734826e460913693f48fb70d51ebc21e81a9e4a/LICENSE.md) |
| BioGenesis | Cell states, rules and palette evolution on a bounded grid. | [Source](https://github.com/xbmc/screensaver.biogenesis/tree/128c9706f0ea529b83421590c947e23ce2b8367a/src) · [License](https://github.com/xbmc/screensaver.biogenesis/blob/128c9706f0ea529b83421590c947e23ce2b8367a/LICENSE.md) |
| CpBlobs | Animated inverse-square metaball field, sampled at reduced resolution. | [Source](https://github.com/xbmc/screensaver.cpblobs/tree/af5e00e8fbe11487b6ddc7e44c6875f14330d034/src) · [License](https://github.com/xbmc/screensaver.cpblobs/blob/af5e00e8fbe11487b6ddc7e44c6875f14330d034/LICENSE.md) |
| Greynetic | Scrolling history of colored rectangles with a bounded box count. | [Source](https://github.com/xbmc/screensaver.greynetic/tree/1466522cbde3d55b3c95e247852b357491749e5a/src) · [License](https://github.com/xbmc/screensaver.greynetic/blob/1466522cbde3d55b3c95e247852b357491749e5a/LICENSE.md) |
| Matrix trails | Falling columns and intensity decay with glyphs reduced from the upstream atlas. | [Source](https://github.com/xbmc/screensaver.matrixtrails/tree/4b5feb0c328c4237a1b476adc6be7e2a89ffcbf1/src) · [License](https://github.com/xbmc/screensaver.matrixtrails/blob/4b5feb0c328c4237a1b476adc6be7e2a89ffcbf1/LICENSE.md) |
| Ping Pong | Ball motion, paddle pursuit and boundary collisions. | [Source](https://github.com/xbmc/screensaver.pingpong/tree/e070c19ef335dfb0a29dba159b1c58c2c4cdf924/src) · [License](https://github.com/xbmc/screensaver.pingpong/blob/e070c19ef335dfb0a29dba159b1c58c2c4cdf924/LICENSE.md) |
| Pyro | Rocket, fuse and shrapnel simulation rendered as particles. | [Source](https://github.com/xbmc/screensaver.pyro/tree/da6819f064b3b2b8cd5d05a0d6bdbb85b74dd3ee/src) · [License](https://github.com/xbmc/screensaver.pyro/blob/da6819f064b3b2b8cd5d05a0d6bdbb85b74dd3ee/LICENSE.md) |
| Stars | Moving star field with perspective projection and trails. | [Source](https://github.com/xbmc/screensaver.stars/tree/f56c233836b86d8843e3c8ea80d1cf7115b3e277/src) · [License](https://github.com/xbmc/screensaver.stars/blob/f56c233836b86d8843e3c8ea80d1cf7115b3e277/LICENSE.md) |
| Lorenz | Animated projection of the Lorenz trajectory credited to Sören Sonnenburg. Alwin Esch ported the reference to Kodi. | [Source](https://github.com/xbmc/screensavers.rsxs/tree/293dccf853a9d9e2c765440c9e78b088561033aa/src/lorenz) · [License](https://github.com/xbmc/screensavers.rsxs/blob/293dccf853a9d9e2c765440c9e78b088561033aa/LICENSE.md) |
| Plasma | Coupled RGB field and rate-limited color evolution credited to Terence M. Welsh. Alwin Esch ported the reference to Kodi. | [Source](https://github.com/xbmc/screensavers.rsxs/tree/293dccf853a9d9e2c765440c9e78b088561033aa/src/plasma) · [License](https://github.com/xbmc/screensavers.rsxs/blob/293dccf853a9d9e2c765440c9e78b088561033aa/LICENSE.md) |
| SpiroGraphX | Moving multi-loop spirograph curves credited to Holmes Futrell. Alwin Esch ported the reference to Kodi. | [Source](https://github.com/xbmc/screensavers.rsxs/tree/293dccf853a9d9e2c765440c9e78b088561033aa/src/spirographx) · [License](https://github.com/xbmc/screensavers.rsxs/blob/293dccf853a9d9e2c765440c9e78b088561033aa/LICENSE.md) |

## Verification and coverage

On a physical original Xbox, the screensaver picker exposed Gameplay previews and Preview started a clip. Back returned to the selected Preview row. In a second run, the controller opened all nine standalone graphical effects through the picker. Two Cam Link frames taken during each preview showed the expected scene changing. For each of the three Really Slick adaptations, a separate xemu run reached the screensaver window from Home after the one-minute idle timer. These runs checked window activation. Their appearance on a physical Xbox is still unverified. A separate 320-frame test exercised each of the twelve simulations on the development PC.

ShaderToy requires an executable fragment-shader pipeline. The Xbox effects window currently draws a software-generated surface. The remaining 20 effects in the reviewed Really Slick collection have no Xbox adaptation in this build. [ShaderToy renderer](https://github.com/xbmc/screensaver.shadertoy/blob/354af77253fa0aa93fa61e267c9c736900b20147/src/main.cpp) · [Really Slick source inventory](https://github.com/xbmc/screensavers.rsxs/tree/293dccf853a9d9e2c765440c9e78b088561033aa/src)

## Classic MilkDrop frame rate

Each MilkDrop frame warps the previous frame. projectM’s fallback path drew the frame on screen and copied it into a texture with `glCopyTexSubImage2D`. On XODK that copy reads the framebuffer back through the CPU and decodes each pixel. On the 128 MiB Xbox, a 6-second profile of the music screen found that the copy took about 94% of each frame. The engine needed about 270 ms a frame, so the music screen showed 3 to 4 frames a second.

The Xbox build now draws each frame into one of two textures through a framebuffer object and swaps them, so nothing is read back. The same presets then drew at 30 to 60 frames a second. The textures are 512 pixels square on a 128 MiB console, and 256 on a stock 64 MiB console to save 1.5 MB. The engine also builds at `-O2` instead of `-Os`, which made the heaviest presets 5 to 30% faster. The music screen logs each preset’s frame rate over its first four seconds as `MilkDrop preset "…" drew … frames a second`.

### Choosing the preset pack

The 14,536 presets in projectM’s Cream of the Crop, MilkDrop original and classic packs were reduced to 2,000 unique presets without pixel shaders or textured shapes. 374 of them, across every Cream of the Crop category and the original pack, were captured on the 128 MiB Xbox while an album played. A shortlist of 74 was checked again with the faster build. The 39 kept drew between 23 and 60 frames a second, with 20 of them at 60. Very dark, washed-out and near-duplicate presets were left out, as were a few fluid presets that ran at 12 to 19 frames a second. [Preset credits](LICENSE-CREDITS.md#milkdrop-preset-pack)

## Classic MilkDrop memory regression

In Listen, select **MilkDrop (classic)** under the music player’s visualisation setting. Open Now playing while a song plays. Back returns to the browser and leaves the song playing. The engine receives stereo PCM and loads every preset in the add-on’s presets folder. Next and Previous step through them by name, White shows them as a filmstrip, and the timed change every 25 seconds picks one at random.

Three visits to Now playing in 128 MiB xemu exposed a leak. Free memory at Home fell to 66,711,552, 58,658,816 and 50,601,984 bytes. Removing an unused preset-transition matcher and releasing the engine’s transition resources changed those three readings to 74,653,696 bytes each. In 64 MiB xemu, the three readings were 8,462,336 bytes each. Both guests played a generated WMA soundtrack during the test. The waveform changed on pause and resumed with playback.

A separate 64 MiB guest played a 155-second generated stereo WMA. During 115 seconds on Now playing the renderer changed from Circles to Orbits to Stereo lines and back to Circles. The transport progressed from six seconds to 1:58. Captures showed a green circular waveform, amber orbits, and two blue traces. A second pass checked the revised Orbits shapes at 50 and 55 seconds.

The CC0 *Aria* by Kimiko Ishizaka also played to natural EOF with classic presets in 64 MiB xemu. At two points Back returned to browsing while audio continued, and Show on TV reopened the visualisation. The player finished at PCM frame 13,209,984 and returned to Home.

The [soundtrack fixture generator](tools/music-parity/make-soundtrack.py) creates two WMAv2 tones and an ST.DB in a new local directory. Copy those files to the system music directory of a disposable test disk to exercise Listen → Xbox soundtracks → Piano étude. The second track is in a later slot after several empty slots. Verify both track labels, their 20-second durations and natural endings. On a console with existing soundtracks, use the installed album for the read-only check.

### Classic presets and WMA on the physical Xbox

On the 128 MiB Xbox, the HDMI recording showed Circles, Orbits, Stereo lines, then Orbits again after Next, Next and Previous. The 440 Hz WMA tone was audible, fell silent during pause, and returned on resume. Back returned to Home with the song playing. Reopening Now playing showed Circles and the song overlay. This uses projectM’s classic preset engine. The legacy Xbox .vis binary and MilkDrop 2 shader presets remain separate compatibility work.

The console’s system ST.DB contained one empty album, zero numbered music directories and zero WMA files. Listen hides this empty source. For the populated hardware check, a QA build changed the soundtrack directory to a private test folder. The database and decoder code matched the release build. Listen listed the two song names from the generated album, including the one after an empty database slot. Both the stereo and mono WMAv2 tracks reported 20-second durations, rendered classic visualisation and reached natural EOF at PCM frame 880,640. The console’s system database was read only. Playback of an existing CD-ripped album on physical hardware remains unverified.

In a 64 MiB guest playing the same Bach recording, Orbits remained visible through 74 seconds with the preset locked. After unlocking, the classic engine’s timed crossfade produced effectively black frames at 90, 110 and 140 seconds. Automatic preset changes on Xbox now use the same direct cut as the preset buttons. In the repeat, the locked Orbits frames were visible throughout and the three later frames showed active green and blue waveforms.

The final build also ran on the 128 MiB physical Xbox. During Bach’s *Aria*, dashboard captures at 24, 45 and 72 seconds showed the locked orange Orbits preset. After unlock, the 90- and 110-second captures showed the green waveform. The console returned to Redux after the test, then the installed Omega build opened Home.
