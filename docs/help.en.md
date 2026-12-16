# Getting started

Open Docks → Broadcascript in OBS. You can script a video, preview it and record it without an API key. To try this example, pick a PNG image. Try this example before going live. Turn off Studio Mode and stop recording, the virtual camera and the replay buffer.

## Move an image

1. Click New project, enter a name, choose a location and click Create.
2. Click Add files and choose your PNG.
3. Paste this example into Script. Replace `title.png` with your file name.
4. Click Play. The image appears near the top left. After one second it moves to the right.

```js
const title = image("images/title.png");
title.position(40, 40).show();
wait(1);
title.moveTo(400, 40, 2, "smooth");
wait(3);
```

## Record your changes

Change the destination from `400` to `600`. Click Play to see the image travel farther in the same two seconds.

Click Record, check the folder and format, then click Start recording. When the video ends, click Open video in the completion dialog.

# Projects and assets

## Project folder

Broadcascript creates a folder with your project name at the location you choose. Click the name at the top of the dock to open the folder. To resume a project, click Open project and select its folder.

## Add and replace files

Open Assets. Click Add files or drop files into the list. Broadcascript copies them into the project. If a name already exists, the original stays intact and other files are still imported. Check the results for files that need attention.

You can also put files directly in these folders.

- `images/` for PNG and JPEG images
- `audio/` for WAV and MP3 files
- `texts/` for UTF-8 notes or dialogue in .txt or .md files
- `videos/` for MP4, MKV or MOV files. AI Chat sees the first frame.

Replace the copy inside the project under the same name to use a new image, audio clip or MP4 on the next run. Include the folder in the script path, as in `images/title.png`.

To play an MP4, use the path shown in Assets, such as `source("videos/clip.mp4")`. For MKV or MOV, add a local Media Source in OBS and select it using Choose from OBS. To turn reference text into captions, pass the audio file and the actual words to `say`.

## Existing OBS sources

Click Choose from OBS, check the scene items to control and click Apply selection. In Assets, double-click a row under OBS sources to copy its key. Select the items again after moving the project folder.

For a shared source, check the other scenes listed. Position, scale, rotation and visibility apply to the selected scene item. Text, volume and media playback affect all uses of that source.

# AI Chat

## Setup and data sharing

Click Set up AI, enter your own OpenAI API key, review the disclosure and give consent. OpenAI bills API usage separately. You can skip setup and edit the Script tab directly.

Each request sends the following to OpenAI, including assets the script does not use.

- Your request, previous exchanges with replies and the complete script
- Relative paths for all project assets and all text file contents
- Images and their dimensions, audio durations, video durations and dimensions, and the first frame of each video
- OBS canvas dimensions
- Scene and source names, types, keys, original dimensions, positions, scales and visibility of selected scene items

Review Assets before sending. Adding files alone sends nothing. Keep each .txt or .md file in `texts/` below 2 MiB. Larger files block the entire request. Shorten them or move them outside the project.

Deselecting a source removes its entry from the next automatic list. Names or keys already in the chat or script are still included. Broadcascript excludes audio data, full videos and live feeds.

Consent covers later projects and assets. In Settings, review what is sent or change or remove the key. Removing the local key does not revoke it at OpenAI.

## Drafts and conversations

Choosing a prompt appends it to your draft. Press Ctrl+Z to undo the insertion. Broadcascript encrypts drafts in the OBS settings folder on this PC, separately for each project. Reopening the project restores the draft without sending it. Clear the input to remove the draft. Closing the project, exiting OBS, replacing the key or removing it clears the conversation.

If no valid reply was received, the request stays out of later conversations. It returns to the input if the field is empty. If you have started another draft, copy the earlier request from the chat to retry.

## Example requests

- Play audio/music.mp3. Zoom in on images/title.png at 42 seconds, when the chorus starts. No captions.
- Alternate the two portraits as the speakers change.
- Match lines 1 and 2 of texts/lines.txt to 001.wav and 002.wav.
- Delay the second caption by 0.2 seconds without moving the audio.

## Sending and saving

Enter and Shift+Enter insert a line break. Click Send or press Ctrl+Enter. You can type the next request while waiting. Wait for the reply before sending again or recording.

A saved reply ends with “✓ Script updated”. Click Play and request further changes as needed. Updates during playback take effect on the next run. There is no dedicated undo for AI changes.

If you edit the script after sending, your edits take precedence. Broadcascript also skips the update if your OBS source selection differs when the reply arrives. Check Assets and Script, then ask again. Confirming the same selection does not block saving.

Ask AI to fix appends error details to the input. Review any draft already there before sending.

# Script

The Script tab shows `main.js` in the project folder. Click the project name to open the folder and use your own editor. Save as UTF-8. The dock automatically saves your edits and loads changes made outside OBS.

If both versions change, synchronization pauses. Compare the two versions and choose which one to keep. Close postpones the decision. Broadcascript keeps an OBS-side backup in its settings folder and leaves the external file intact. Click Play or reopen the same project after restarting OBS to compare again. If backup fails, copy your edits to another file before closing OBS.

Changes take effect the next time you click Play or Record. The next loop still uses the same script and assets.

# Commands

Write JavaScript in Script. Replace the sample file names, scene names and keys with your own. In Help, click Copy example and choose the first line of the snippet you want.

## Timing

The timeline starts at zero. Use nonnegative seconds. Motion and fades do not advance the time for the next command.

### wait

`wait(seconds)` delays the next command.

```js
image("images/title.png").show();
wait(2);
image("images/title.png").hide();
wait(1);
```

### at

`at(seconds, callback)` schedules actions relative to the start, then returns to the previous time.

```js
at(2, () => image("images/title.png").show());
wait(4);
```

### parallel

`parallel(callback, callback, ...)` starts all branches together. Execution resumes at the latest time reached by `wait` or `say` in any branch. Here the image disappears after three seconds.

```js
parallel(
  () => { image("images/title.png").show(); wait(3); },
  () => { wait(1); audio("audio/bell.wav").play(); }
);
image("images/title.png").hide();
wait(1);
```

## Images, MP4 files and OBS sources

### image

`image(path)` selects an initially hidden image. Chain commands on the same image.

```js
image("images/title.png").position(50, 80).show();
wait(2);
```

### source

Pass the path of an MP4 directly inside the project’s `videos` folder to `source`. This example waits one second, then plays the first three seconds at half size with the sound off.

```js
const clip = source("videos/clip.mp4");
wait(1);
clip.position(100, 80).scaleTo(0.5).volume(0).play();
wait(3);
clip.stop();
```

For a project MP4, `play()` and `show()` display the video. `stop()` and `hide()` hide it. Showing it again starts it from the beginning. Cover it with an image to keep it playing underneath. Use `wait` or another timed action to keep the script running. Video duration does not extend the script. Only audio files support `play(true)`.

`source(key)` selects a scene item you enabled. Copy its key in Assets or find the matching scene and source in the `items` array of `scene.json`.

```js
source("portrait-key").show();
wait(2);
```

### set

`set(text)` changes Text (GDI+). Turn off Read from file in its OBS properties first. You can still move or hide a file-backed source.

```js
source("heading-key").set("Chapter 1");
wait(2);
```

## Motion, scale and rotation

Easing defaults to `"linear"`. Use `"easeIn"` for acceleration, `"easeOut"` for deceleration and `"smooth"` for both.

### position

`position(x, y)` moves immediately. Coordinates are pixels right and down from the top left. Existing items use their OBS alignment point.

```js
image("images/title.png").position(100, 60).show();
wait(2);
```

### moveTo

`moveTo(x, y, seconds, easing)` moves to the given coordinates.

```js
image("images/title.png").show().moveTo(400, 80, 2, "smooth");
```

### scaleTo

`scaleTo(factor, seconds, easing)` scales both axes by the same positive factor. Omit the duration for an immediate change.

```js
image("images/title.png").show().scaleTo(1.5, 2, "easeOut");
```

### rotateTo

`rotateTo(degrees, seconds, easing)` rotates to an angle. Omit the duration for an immediate change.

```js
image("images/title.png").position(300, 200).show().rotateTo(30, 2, "easeIn");
```

## Visibility and fades

### show

`show()` makes the item visible immediately.

```js
// Show the image
image("images/title.png").show();
wait(2);
```

### hide

`hide()` hides the item immediately.

```js
// Hide after two seconds
image("images/title.png").show();
wait(2);
image("images/title.png").hide();
wait(1);
```

### fadeIn

`fadeIn(seconds)` gradually reveals the item.

```js
// Fade in the image over one second
image("images/title.png").fadeIn(1);
wait(3);
```

### fadeOut

`fadeOut(seconds)` gradually hides the item.

```js
// Start a one-second fade after two seconds
image("images/title.png").show();
wait(2);
image("images/title.png").fadeOut(1);
```

## Audio

### audio

`audio(path)` selects music or a sound effect. Playback does not require captions.

```js
audio("audio/bell.wav").play();
```

### play

`play()` plays once. Use `play(true)` to repeat just that audio file and set a duration for the script. Use Loop in the dock to repeat the entire performance.

```js
audio("audio/music.mp3").play(true);
wait(10);
```

For an existing local Media Source, allow playback time explicitly with `wait`. The script does not automatically wait for this source to finish.

```js
source("media-key").play();
wait(5);
```

### stop

`stop()` stops playback. You can also use `play()` and `stop()` with a local Media Source selected by `source`.

```js
const music = audio("audio/music.mp3");
music.play(true);
wait(5);
music.stop();
wait(1);
```

### volume

`volume(gain)` sets the level of a file or local Media Source from 0 for silence to 1 for the original level.

```js
audio("audio/music.mp3").volume(0.2).play();
```

## Captions

### say

`say(path, text, options)` plays a recorded clip with captions and advances by its duration. Optional `delay` starts the caption later and `trim` ends it earlier. Their sum must be less than the clip length. Audio timing stays unchanged. Two `say` clips cannot overlap.

Supply the exact text to display. A path such as `"texts/lines.txt"` appears literally. Broadcascript does not synthesize speech or transcribe clips.

```js
say("audio/001.wav", "Open Settings", { delay: 0.1, trim: 0.2 });
```

### captionStyle

By default, `say` uses a temporary Text (GDI+) source. Call `captionStyle` once to render styled captions on a temporary source. You can draw a background without an image. Use either `captionStyle` or `captions`.

```js
captionStyle({
  font: "Yu Gothic UI", size: 42, bold: true, color: "#FFFFFF",
  background: {color: "#000000", opacity: 0.5, radius: 12, padding: 14},
  outline: {color: "#000000", width: 2},
  shadow: {color: "#000000", opacity: 0.6, x: 4, y: 4},
  align: "center"
});
say("audio/001.mp3", "Sample caption");
```

All properties are optional. Use #RRGGBB colors, opacity from 0 to 1 and pixels for sizes and distances. Positive shadow offsets move right and down.

`align` accepts `left`, `center` or `right`. It sets line alignment and the anchor on the bottom edge of the background. With `align: "center"`, `position: {x: 640, y: 660}` places the bottom center at that point. Captions default to the bottom of the canvas. Insert line breaks if needed.

### captions

`captions(key)` reserves an existing Text (GDI+) source. Turn off Read from file and show the same source in every scene used. OBS controls its style. The original text returns when the layout is restored.

Captions appear above temporary images. Existing OBS sources keep their order. If one covers the captions, move the caption source above it in Sources.

```js
captions("caption-key");
say("audio/001.wav", "Open Settings");
```

## Scenes

### scene

`scene(name, seconds)` switches with the OBS transition. Omit the duration or use zero for the OBS default. Allow the transition to finish before starting another.

```js
scene("Demo", 0.5);
wait(3);
```

# Playback and recording

## Preview

Turn off Studio Mode, the virtual camera and the replay buffer. When you are not streaming, stop any OBS recording before clicking Play. Starting a recording in OBS during an offline preview stops the script. To capture the performance, click Record in Broadcascript.

By default, the script plays once and returns to the original scene and layout. Set these options independently before playback or recording. The dock remembers them for each project.

- Loop repeats the visuals, audio and captions from the starting layout until you click Stop or Stop recording.
- Keep screen on finish or stop leaves the currently visible images, video and captions on screen and stops script audio. With Loop enabled, the label changes to Keep screen on stop. Clips and captions that already ended stay off screen.

Click Restore scene and layout to return to the original position, size, rotation and visibility of scripted items, including any you moved by hand. Other placements keep their changes. Restoring the layout removes temporary assets and restores text, volume and media playback. Playback errors trigger automatic restoration. If Broadcascript started a recording, it waits for the recording to stop before restoring the layout. Deleted sources cannot be recovered.

Broadcascript restores the layout before it plays or records the next performance. Clicking Start Recording in the OBS Controls dock captures the screen you left up. To record the original scene instead, click Restore scene and layout first.

If you leave the closing screen up while live, the layout returns once streaming and recording have both stopped. Switching projects also restores the layout. If you close OBS while holding the screen, reopen the same scene collection with Broadcascript enabled to restore the layout.

## Live playback

When you click Play while live, viewers see and hear the performance. To animate a logo only during your closing remarks, enable Loop and leave Keep screen on stop off. Click Play when you start speaking and Stop when you finish.

The dock disables Record while live. Use Start Recording and Stop Recording in the OBS Controls dock. Playback continues during manual and automatic recording. Stopping the performance leaves both the stream and the OBS recording running.

Broadcascript does not enable local monitoring of project audio while live. Make a short recording before going live to check levels and tracks.

## Output and audio tracks

In OBS Settings → Output, check the folder, format and recording tracks. Both Simple and Advanced modes support file recording. With Custom Output (FFmpeg), OBS uses its FFmpeg path and format.

Record is disabled when output goes to a URL. Under Settings → Output → Recording, change FFmpeg Output Type to Output to File, choose a folder and click OK.

Monitoring may differ from the recording. Check the mixer for duplicate microphone or desktop audio. Sources outside Assets may still be part of the OBS output.

## Recording and playback

Click Record, check the folder and format, then click Start recording. Broadcascript loads project images, audio and the MP4 files used in the script at that point and calculates timing. Changes during recording take effect on the next run. To restore a skipped confirmation, enable Confirm before recording in Settings.

With Loop off, recording stops after the final action. To finish early, click Stop recording. Check the file name and folder in the completion dialog and click Open video.

Elapsed time runs from playback start until OBS confirms the stop. It excludes preparation and includes shutdown processing. Check the player for the exact video duration.

# Troubleshooting

## Missing assets

Compare the reported path with the script. Put images directly in `images/` and audio in `audio/`. If you recreated an OBS source, choose it again and update its key.

## Script error

Click Go to line if available and check quotes and brackets. To avoid overlapping moves or audio, check the timing. Insert `wait(2);` after a two-second move to start the next move when it finishes.

## Failed recording

Stopping before playback begins can leave an unplayable file. Click Record again and wait for playback. Check OBS status, free space and folder permissions. Use Copy details to save the error message.

# Version

Open Help in the dock to see the installed version.
