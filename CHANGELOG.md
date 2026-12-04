# Changelog

## 1.1.1

- **A macOS installer.** `DtBlkFix-macOS.pkg` installs the plugin for your user account, with no admin password and no Terminal command. The zip is still there for installing by hand. The plugin itself is the same as 1.1.0.

## 1.1.0

The first macOS version, and changes to the editor on Windows and macOS. Problems are welcome as issues.

### Added

- **macOS.** A VST3 for Macs with Apple Silicon (macOS 11 or later), with the same editor, presets and skins as the Windows version. It reads settings saved by 1.0.0.

### Fixed

- **+ and the settings gear doubled the window.** On a Retina display the editor reported the size it's drawn at (twice the size picked), so + and the gear jumped to 200% and more. The Size list shows the right size too.
- **Picks in the preset list and the settings' lists did nothing,** and the first item of any list (the first preset, the smallest size, the Original skin) could never be picked.
- **Clicking a spectrogram again while its list was open could crash the host.** A click in the editor while a list is open now just closes the list.
- **The preset name box was tiny** (its font size arrived after it opened) and dark; it's now the editor's size, white like the Windows one, and keeps to 31 characters.
- **A double-click left the fine & coarse sliders on screen** (and a toggle drawn pressed).
- **The mouse wheel and trackpad barely moved anything,** and went the wrong way with natural scrolling.
- **Parts of the editor could be drawn in the wrong place** while the window was being sized.
- **The mouse cursor could stay a left-right arrow** after dragging both ends of an effect's range.
- **Small value pop-ups could stay on screen** after the host was minimized or another app came to the front.

### Changed

- **Window size.** Dragging keeps the editor's shape: it scales while you drag, then redraws sharp and the window snaps to it, with no empty space around it.
- **Saving a preset:** the save button turns into a check mark while you type the name (click it or press Enter to save), a name that's already a preset asks before replacing it, and clicking anywhere else cancels.
- **Size and skin are the same everywhere.** The last size and skin picked are used by every instance, in every project, from a settings file, instead of being saved with each project. Older projects still load; their size and skin are ignored.
- **The smallest size is 100%.** 75% is gone from the Size list.
- **Dark skin: the fine & coarse sliders are the original's,** which are easier to read than darkened ones.
- **Settings page:** Size and Skin are centred, with a credit line at the bottom (Darrell Tam, Dan Smith's x64 port, and this refresh); the names in it are blue links to their pages, with a hand cursor over them.

### Removed

- **Style.** Boxes is gone, and with it the Style setting; values are drawn as outlined text, as in the original. Projects saved with Boxes load as normal.

## 1.0.0

The first release of DtBlkFix: Darrell Tam's DtBlkFx with the fixes below. The engine is the same, and the audio is bit-identical to the original except for Sync, which is now always on.

### Fixed

- **Timing.** The output was delayed by one block while the host was told the latency was zero, so at the default settings everything came out a beat late. The delay is now always one block and reported, so the host compensates for it. The Delay control is gone.
- **Song sync.** Sync is always on: whenever the host gives a song position, a block starts on every beat, including the first beat after a loop or jump, at any buffer size. The original only synced with the Sync switch on, read the tempo and song position about once a beat (so blocks drifted off the beat after loops, jumps and tempo changes, and where they landed depended on the buffer size), and skipped a beat that fell less than a 16th of a beat after a block start. While the transport is stopped, the beat grid keeps running from where it stopped. With no song position there's no beat, and blocks aren't synced (the original used an arbitrary grid). The Sync control is gone.
- **Window size.** Drag the window to any size and shape; the editor scales to the largest size that fits (75 to 300%), centred. Or pick 75, 100, 125, 150 or 200% in the settings. Text and lines are drawn at that size and the images smoothly scaled. It's saved with the plugin's state.
- **Skins.** Original, Dark and Warm, in the settings, saved with the plugin's state. A skin is a folder of the same images the plugin always loaded, so you can add your own in `dtblkfx\skins`.
- **Presets and settings.** A bar at the top of the editor: the preset's number and name (click for the list, with Reset this preset at the end), ← → for the previous and next, save, and a gear that opens the settings (Size, Skin, Style) in place of the spectrograms.
- **Top strip.** One line: MixBack, Power, Overlap and BlkLen, each with its value beside it. The block length reads in ms and samples, e.g. "92.9 ms · 4096".
- **User presets.** Save the current settings under a name; they're listed under User after the factory presets, and each is a text file in `Documents\DtBlkFix\Presets` in the factory presets' format.
- **Style.** Boxes puts each value in a box, in the top strip and the effect rows, which is easier to read; Original keeps the outlined text. Pick it in the settings. It's saved with the plugin's state.
- **Effect rows.** Only the effects in use get a row. **+** adds one (a Filter over the whole range at 0 dB, which changes nothing until you edit it) after the last effect, and the **×** on a row removes that effect and moves the ones below up, so the chain stays in the order shown.

### Changed

- 64-bit VST3, built with JUCE 8, with the original editor inside. The VST2 SDK isn't needed to build it.
- Own plugin ID and name, DtBlkFix, so it installs next to the original.
- Ships as one file, `DtBlkFix.vst3`, to copy into the VST3 folder. It carries FFTW, the presets, the images, the skins and the licenses, and unpacks them to `%LOCALAPPDATA%\DtBlkFix\1.0.0` the first time it loads.
- The plugin's 44 parameters, the factory presets and the format of the saved settings are the original's.
