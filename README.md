# Operatsiya Tishina (Операция «Тишина»)

A narrative-driven radio interception and direction-finding game
set within a fictional authoritarian state.

Developed by Roman Grixti for COMP3016 CW2.

## System Requirements

- 64-bit Windows 10 or 11
- OpenGL 4.3-compatible graphics hardware and drivers

## Build Requirements

- Visual Studio 2022
- Desktop development with C++ workload
- MSVC v143 build tools
- Windows SDK
- C++17
- vcpkg

## Dependencies

| Library | Tested version |
|---|---|
| GLFW | 3.5.1 |
| GLAD | 0.1.36 |
| Assimp | 6.0.6 |
| irrKlang | 1.6.0 |

Development vcpkg repository revision:
`93ad765c7b66ab9ce97469ec23a90b15c3a14ee5`

Windows Imaging Component (WIC) is used for image decoding.

## Building from Source

### Install vcpkg Dependencies

Using PowerShell from the standalone vcpkg installation directory:

```powershell
.\vcpkg.exe install glfw3:x64-windows "glad[gl-api-43]:x64-windows" assimp:x64-windows
.\vcpkg.exe integrate install
```

### Compile the Project

1. Open `OperatsiyaTishina.sln` in Visual Studio 2022.
2. Select the Release configuration and x64 platform.
3. Select Build > Rebuild Solution.
4. Run the application using Ctrl + F5.

irrKlang is configured through relative project paths.
Its runtime DLL is copied to the output directory automatically
during compilation.

The application requires the accompanying Assets and Shaders
directories. Preserve the supplied directory structure.

## Controls

### Menu

| Input | Action |
|---|---|
| Enter | Start or resume operation |
| Escape | Pause or resume operation |
| H | Open or close the operator field manual |
| Left / Right Arrow | Navigate field manual pages |
| R | Restart operation from the pause menu |
| M | Return to the main menu from the pause menu |
| Q | Quit from the pause menu |

### Camera and Navigation

| Input | Action |
|---|---|
| Mouse movement | Look around when camera look is active |
| Right-click + drag | Look around the room |
| Left-click equipment | Focus on the selected equipment |
| 1 | Focus on the signal CRT |
| 2 | Focus on the recording and playback CRT |
| 3 | Focus on the direction-finding CRT |
| 4 | Focus on the plotting map |
| Right-click | Close the active map document, deselect an instrument or return to the previous camera view |
| Escape | Open the pause menu |
| W / A / S / D | Move around the listening room |

### Radio Receiver

| Input | Action |
|---|---|
| Left-click + drag tuning knob | Adjust coarse frequency (25 kHz steps) |
| Left / Right Arrow | Adjust coarse frequency when focused on the radio |
| Left-click + drag FINE TUNE knob | Adjust frequency precisely (1 kHz steps) |
| Left-click + drag GAIN knob | Adjust receiver gain |
| Left-click + drag BANDWIDTH knob | Adjust receiver bandwidth |
| Up / Down Arrow | Increase / decrease bandwidth when focused on the radio or a monitor |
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

Recordings are displayed on the upper-right CRT, including their captured waveform, playback progress and recording-quality indicator. Recovering a sufficiently clear voice interception is required before submitting a position report.

### Direction Finding

| Input | Action |
|---|---|
| B | Capture a stable bearing when focused on a monitor |
| Left-click BEARING button | Capture a stable bearing |

The lower-right CRT displays the direction-finding radar. Captured bearings are measured clockwise from north and include an estimated uncertainty. Local bearings are recorded in the signal measurement log and trigger supporting intelligence reports from remote listening posts during an active mission.

### Map Navigation

| Input | Action |
|---|---|
| Left-click map / 4 | Focus on the plotting map |
| Mouse wheel | Zoom in / out |
| Middle-click + drag | Pan around the map |
| Right-click | Return to the previous camera view when no instrument or document is active |

### Plotting Instruments

The ruler, protractor, pencil and drawing compass can be selected and manipulated independently.

| Input | Action |
|---|---|
| Left-click instrument | Select an instrument |
| Left-click + drag | Move the selected instrument whilst preserving the mouse grab position |
| Q | Rotate selected instrument anticlockwise |
| E | Rotate selected instrument clockwise |
| Shift + Q / E | Rotate slowly for precise adjustments |
| Page Up | Snap and rotate 90° anticlockwise |
| Page Down | Snap and rotate 90° clockwise |
| Home | Reset selected instrument orientation |
| Ctrl + Home | Reset ruler, protractor and pencil orientations |
| C | Position the selected protractor's centre or compass needle under the cursor |
| Right-click | Deselect the active instrument or exit drawing mode |
| Left-click empty map | Deselect an ordinary selected instrument; retain compass or pencil mode |

Resetting an instrument restores its orientation without deliberately resetting its position. Instruments remain where they are placed during the current game session.

The protractor can be used to measure a bearing clockwise from north, whilst the ruler can be used to extend that bearing across the map.

### Pencil Drawing

Pencil drawing is available when focused on the plotting map.

| Input | Action |
|---|---|
| P | Toggle pencil drawing mode |
| Left-click + drag | Draw a freehand graphite stroke |
| Shift + left-click + drag near ruler edge | Draw a straight line constrained to the ruler's edge |
| Shift + left-click near protractor graduations | Mark the nearest protractor graduation |
| Ctrl + left-click | Erase the nearest complete stroke |
| Ctrl + Z | Undo the previous drawing operation |
| Ctrl + Backspace | Clear all pencil markings |

When pencil mode is enabled, the 3D pencil follows the mouse cursor. Pencil marks are stored in map coordinates, so they remain aligned with the map when zooming or panning.

Drawings persist when switching between the radio and map during the same game session, but are not yet saved between game launches.

### Drawing Compass

The drawing compass allows the player to plot distances reported by remote listening posts and combine circular arcs with bearing lines to estimate a transmitter's position.

| Input | Action |
|---|---|
| V | Toggle compass mode |
| Left-click compass | Select the compass |
| Left-click + drag compass | Move the compass from any clicked part without snapping the needle to the cursor |
| C | Position the compass needle directly under the cursor |
| Up / Down Arrow | Increase / decrease the compass opening |
| Shift + Up / Down Arrow | Adjust the compass opening more precisely |
| Q / E | Rotate the compass anticlockwise / clockwise around its needle |
| Shift + Q / E | Rotate the compass slowly for precise adjustments |
| Page Up / Page Down | Snap and rotate 90° anticlockwise / clockwise |
| Home | Reset the compass to horizontal alignment |
| Shift + left-click + drag | Rotate the compass with the mouse and draw an arc from its existing graphite tip position |
| Release left mouse button | Finalise the compass arc |
| Left-click ruler or protractor | Switch to that instrument if the compass is not underneath the cursor |
| Right-click | Deselect the compass; cancel an unfinished compass arc |
| P | Switch to pencil mode |

The compass needle stays stationary whilst its opening or rotation is adjusted. The player sets the radius manually using the map grid or ruler. When drawing, the graphite tip follows the compass's relative rotation rather than snapping towards the mouse. Circles can be drawn at the reported distance and at its lower and upper uncertainty bounds.

Compass markings use the same persistent drawing system as pencil markings and can be undone, erased or cleared using the pencil editing controls. A completed compass drawing operation is treated as one undo action. The compass takes selection priority when its physical geometry overlaps another plotting instrument.

### Signal Measurement Log

| Input | Action |
|---|---|
| L | Open / close the signal measurement log when focused on the map |
| [ | View older measurement entries |
| ] | View newer measurement entries |
| Right-click | Close the log when it is the active map document |

The log records local and remote bearing measurements and remote distance estimates, including the mission number, transmission frequency, listening post coordinates and measurement uncertainty. Supporting intelligence is recorded once the associated incoming communication has finished printing. Measurements from earlier missions remain available during the current game session.

### Incoming Communications

| Input | Action |
|---|---|
| I | Open / close the communications log |
| , (Comma) | View older communications |
| . (Full stop) | View newer communications |

Incoming operational directives, remote listening post reports and headquarters responses are printed progressively, accompanied by mechanical teleprinter sounds. Reports may provide bearings, estimated distances or equipment-unavailability notices.

Communications can be reviewed in the log after their initial notification disappears.

### Position Reporting and Mission Progression

| Input | Action |
|---|---|
| G | Open / close the position report when focused on the map |
| 0–9 / numeric keypad | Enter the six-digit grid reference |
| Backspace | Remove the last entered digit |
| Enter / numeric keypad Enter | Submit the position report to headquarters |
| Right-click | Close the position report when it is the active map document |

The first three digits of a grid reference represent the easting and the final three digits represent the northing, each to the nearest 0.1 km. Leading zeroes must be included where necessary.

Each mission begins with an operational directive specifying a frequency search range. The player must recover the voice interception, capture a local bearing, receive the required supporting intelligence and manually determine the estimated transmitter position.

Headquarters validates the submitted coordinates against a mission-specific acceptance polygon, with an additional 100-metre plotting tolerance. Required intelligence must also have been collected. Remote reports must have finished printing before the position report can be accepted. Drawing particular lines or circles, opening the notebook and acknowledging individual messages are not mandatory for report acceptance.

An accepted position report completes the current mission and allows the next operational directive to arrive. Incorrect or incomplete reports can be corrected and resubmitted.

### Debugging

| Input | Action |
|---|---|
| F1 | Toggle debug orbit camera |
| F3 | Toggle unrestricted testing movement when in the standing view |
| F4 | Toggle performance testing with VSync disabled during testing |

The Visual Studio debug console also displays information such as radio frequency, signal strength, reception clarity, recording status, captured bearings, plotting instrument interactions, incoming communications and mission progress.

---


