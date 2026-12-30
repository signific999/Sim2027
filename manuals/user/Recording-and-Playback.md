# Recording and playback

For the F-14B landing, run [Replay-Truman-Recovery.cmd](../../scripts/launch/Replay-Truman-Recovery.cmd) with the recording installed at `recordings/F14B-Truman-Wire3.simrec`. The Playback panel opens paused at the first sample. Select **0.25x** for slow motion. The separate Run-Truman-Recovery launcher starts a live approach.

For other takes, add `--playback "path to file.simrec"` to a `--scenario` or `--vehicle` launch. Close playback to return to the live start.

Start a vehicle or scenario in Sim2027. Give the simulator window keyboard focus.

| Shortcut | Action |
| --- | --- |
| Ctrl+Shift+F1 | Choose a .simrec file and start recording. Press again to stop and save. |
| Ctrl+Shift+F2 | Open a recording. Press again to close it and return to the live scene. |
| Ctrl+Shift+F3 | Hide or show the recorder or playback window for clean video capture. |

Stop recording before opening a take. The recorder includes every unit in the scene, including parked vehicles. The clock follows completed simulation updates. Reset ends recording. The recording window shows the time, unit count and compressed output size. Allow space for the entire flight. If the writer falls behind or runs out of space, capture stops.

For best results start the same scenario with the original assets, environment and liveries. The simulator requires the same world body. During playback the live scene is set aside. The simulator can reconstruct a different group of vehicles from installed folders on that body with default liveries. Changes to the installed definitions can invalidate a recording.

## Review a flight

Play starts at normal speed. Use the negative speeds to rewind, positive speeds to advance and 0.25x for slow motion. Pause and step by one recorded update. Drag the slider or type elapsed seconds and click Go. Set In and Set Out mark the interval for Loop. Clear marks restores the entire take. Use the Event buttons to visit wheel loading, wire engagement or release. Events belong to the whole scene.

Click back in the simulator for normal camera controls. Free view is the default. Cycle visible sources and select Normal to occupy the selected cockpit locally. Look around, zoom or adjust the time of day as usual. Pilot view follows the recorded view selection and camera controls. Choose Free view to resume directing. Live controls cannot fly a recorded vehicle. Audio is muted while paused or reversing.

To arrange shots, pause at the beginning, choose a view and click Add cut. Repeat at each cut point. Go to Start, choose Play cuts and press Play. Each cut recalls a view, subject, camera settings and lighting offset. Put the first cut at zero for consistent starts. Hide the panel and use your screen recorder. Cuts and loop marks last until the file is closed. Clear cuts removes all shots in the open review.

## World Editor

Choose **Live > Open recording**. The same transport works offline. Choose a participant from the Live menu to center the map and follow it. Markers and trails use the recorded positions. Trails build during forward playback and reset after large jumps. Installed models supply a 3D preview. If loading a model fails, the editor reports the problem and keeps the markers. Close the recording to return to the live source and draft display.

## Analysis

Next observer and Next target cycle the comparison pair. Range is in metres. Positive closure means the gap is shrinking. Relative bearing is clockwise from the observer's heading. Height is target altitude minus observer altitude. The velocity comparison uses local east, north and up components and is intended for nearby participants.

For a worked example, record **TrumanRecovery.xml** for at least ten seconds. Select the aircraft as observer. For an authored recovery the panel shows lateral offset positive to port, vertical error positive above the commanded approach path, and sink speed positive down relative to the moving ship. Wire zero means no current catch. Loop the final seconds and compare cockpit, deck and follow views.

## Limits

This version stores samples at scene-update boundaries. Slow motion and reverse show the saved samples without interpolation. Events shorter than an update may be missed. Files are for review only. They cannot resume flight from a saved instant. Specialized systems, weather, transient effects, audio, head tracking, interplanetary transitions and asset changes may differ from the original. Use trusted recordings from the same build. There is no video encoder or persistent shot editor.
