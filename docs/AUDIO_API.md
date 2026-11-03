# Audio API

`Sound`. For MPEG video playback, see [Video](VIDEO.md).

## Sound module

* `Sound.setVolume(volume)` - Set master volume.
* `Sound.findChannel()` - Returns the first free channel found to be used on sound effect playback.
* `const bgm = Sound.Stream(path)` - Loads an audio stream file (WAV, OGG)

  **Methods:**
  * `play()` - Play (or resume) audio stream.
  * `free()` - Free audio stream from memory.
  * `pause()` - Pause audio stream.
  * `playing()` - Check if the audio stream is being played.
  * `rewind()` - Restart audio to its beginning (should call `play()` again if it's not the current track).

  **Properties:**
  * `position` - Current track playtime in msec, you can get or change.
  * `length` - Current track duration in msec, read-only property.
  * `loop` - If the track is played in a loop, you can get or change.

* `const shoot_sfx = Sound.Sfx(path)` - Loads a sound effect (ADPCM)

  **Methods:**
  * `play(*channel*)` - Play sound effect, returns the channel index used. If channel isn't specified, it will automatically use a free channel.
  * `free()` - Free sound effect from memory.
  * `playing(channel)` - Check if the sound effect is being played on the specified channel.

  **Properties:**
  * `volume` - Current sound effect volume, you can get or change from 0 to 100.
  * `pan` - Sound effect spatial setting, you can get or change from -100 (left) to 100 (right), 0 is the center.
  * `pitch` - Pitch descriptor from -100 to 100, default 0; see the audsrv limitation below.

### Preparing ADPCM effects

`Sound.Sfx` expects the PS2SDK/audsrv **APCM** container, usually named
`.adp`. A WAV containing IMA/MS ADPCM, a raw PSX ADPCM stream, or a Sony VAG
file is not interchangeable with this container. Convert PCM WAV files with
PS2SDK's `adpenc`:

```sh
adpenc effect.wav effect.adp
```

The APCM v1 header is 16 bytes, with little-endian integers:

| Offset | Size | Value |
| --- | --- | --- |
| 0 | 4 | ASCII `APCM` |
| 4 | 1 | Version (`1`) |
| 5 | 1 | Channels (`1` for mono, `2` for stereo) |
| 6 | 1 | Loop flag |
| 7 | 1 | Reserved |
| 8 | 4 | SPU pitch: `floor(sampleRate * 4096 / 48000)` |
| 12 | 4 | Source sample count |

The encoder writes PSX/SPU ADPCM blocks after the header. Each mono block
occupies 16 bytes and decodes to 28 samples. Keep the encoder's padding and
end/loop flags. Mono, 16-bit PCM at 22050 Hz is a useful input for short game
effects; encoding happens offline, and only the `.adp` needs to ship.

The current SFX mixer exposes channels **0–23**. Use explicit channels for
reserved sounds, or check `Sound.findChannel()` before playback; it returns
`-1` when every channel is occupied. Do not pass `-1` to `play()` when the
pool is full. Loading a missing SFX file is not safely rejected by the
current native loader, so package the assets with the application.

SFX `volume` and `pan` are stored until the next `play()` call.
Changing these properties alone does not retune an already playing voice.
The bundled audsrv caches SPU pitch when loading the APCM and plays by sample
ID. Athena's `pitch` setter updates the EE descriptor, which this audsrv does
not use on playback. For audible RPM changes, prepare separate recordings at
the desired rates offline; do not infer a shorter playback duration from
the runtime `pitch` property.
The current audsrv rejects playback on an occupied channel; Athena's wrapper
still returns the requested channel, so this return value alone does not
confirm that a new sample started. Check `playing(channel)` before reusing
a voice. Selecting a shorter recording does not shorten one already playing.

There is no SFX `stop()` or `pause()` method. The native wrapper applies
channel volume/pan before submitting playback. Requesting a silent SFX with
volume zero on an occupied voice therefore mutes it, while the old sample
keeps running until its natural end. It does **not** replace that sample;
retain the old voice's ownership until `playing(channel)` becomes false.

For continuous engines, use a steady sample body with short, overlapping
join fades and schedule the next start from the recording's actual duration.
Full-length fades audibly modulate the engine's level. A spare
voice avoids busy-channel reuse during RPM changes and pause/resume.
