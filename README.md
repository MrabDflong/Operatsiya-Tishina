
## Controls

### Camera and Navigation

| Input | Action |
|---|---|
| Mouse movement | Look around when camera look is active |
| Right-click + drag | Look around the room |
| Left-click equipment | Focus on the selected equipment |
| Escape | Exit the current focus view; exit the game from the non-focused view |
| F1 | Toggle free camera mode |

### Radio Receiver

| Input | Action |
|---|---|
| Left-click + drag tuning knob | Adjust coarse frequency (25 kHz steps) |
| Left / Right Arrow | Adjust coarse frequency when focused on the radio |
| Left-click + drag FINE TUNE knob | Adjust frequency precisely (1 kHz steps) |
| Left-click + drag GAIN knob | Adjust receiver gain |
| Left-click + drag BANDWIDTH knob | Adjust receiver bandwidth |
| Up / Down Arrow | Increase / decrease bandwidth |
| M | Toggle audio mute |
| Left-click MUTE button | Toggle audio mute |

The radio controls allow the player to locate transmissions, fine-tune their frequency and adjust bandwidth to improve reception.

### Recording and Playback

| Input | Action |
|---|---|
| R | Start recording when focused on the radio or a monitor |
| P | Start / stop recording playback when focused on the radio or a monitor |
| Left-click RECORD button | Start recording |
| Left-click PLAY button | Start / stop playback |

Recordings are displayed on the upper-right CRT, including their captured waveform, playback progress and recording-quality indicator.

### Direction Finding

| Input | Action |
|---|---|
| B | Capture a stable bearing when focused on a monitor (doesn't affect gameplay yet) |

The lower-right CRT displays the direction-finding radar. Captured bearings are measured clockwise from north.

### Map Navigation

| Input | Action |
|---|---|
| Left-click map | Focus on the plotting map |
| Mouse wheel | Zoom in / out |
| Middle-click + drag | Pan around the map |
| Escape | Return to the seated view |

### Plotting Instruments

The ruler, protractor and pencil can be selected and manipulated independently.

| Input | Action |
|---|---|
| Left-click instrument | Select an instrument |
| Left-click + drag | Move the selected instrument |
| Q | Rotate selected instrument anticlockwise |
| E | Rotate selected instrument clockwise |
| Shift + Q / E | Rotate slowly for precise adjustments |
| Page Up | Snap and rotate 90° anticlockwise |
| Page Down | Snap and rotate 90° clockwise |
| Home | Reset selected instrument orientation |
| Ctrl + Home | Reset all instrument orientations |
| Left-click empty map | Deselect instrument (other than pencil) |

Resetting an instrument restores its orientation without deliberately resetting its position. Instruments remain where they are placed during the current game session.

### Pencil Drawing

Pencil drawing is available when focused on the plotting map.

| Input | Action |
|---|---|
| P | Toggle pencil drawing mode |
| Left-click + drag | Draw a freehand graphite stroke |
| Ctrl + left-click | Erase the nearest complete stroke |
| Ctrl + Z | Undo the previous drawing operation |
| Ctrl + Backspace | Clear all pencil markings |

When pencil mode is enabled, the 3D pencil follows the mouse cursor. Pencil marks are stored in map coordinates, so they remain aligned with the map when zooming or panning.

Drawings persist when switching between the radio and map during the same game session, but are not yet saved between game launches.

### Debugging

| Input | Action |
|---|---|
| F1 | Toggle debug camera mode |

The Visual Studio debug console also displays information such as radio frequency, signal strength, reception clarity, recording status and captured bearings.

---

**Note:** Controls are still subject to change as the game is developed. Ruler-assisted straight-line drawing, the drawing compass and the government reporting system are planned features.
