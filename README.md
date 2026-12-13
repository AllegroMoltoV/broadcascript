# Broadcascript

![Broadcascript](.soko-kun/logo.png)

A Windows x64 dock for OBS Studio 33 that plays a JavaScript timeline and records it with OBS. Animate screenshots, switch scenes and sync captions to local narration clips. Includes project skills for Codex and Claude Code. The dock is in Japanese.

![Recorded motion and subtitles](.soko-kun/image.gif)

## Installation

Close OBS. Extract the Windows release ZIP under `%ProgramData%\obs-studio\plugins` or under `plugins` in a portable OBS installation. Keep the directory structure, including the isolated worker. The main module is `broadcascript/broadcascript.dll`. Restart OBS and open **Docks → Broadcascript**.

1. Choose an empty local directory with **作品を開く / 作成**. Use a separate folder for each project. The dock creates `main.js`, two media folders and two project-local skills.
2. Add PNG or JPEG files to `images/` and WAV or MP3 clips to `audio/`. Use direct children only. Click **素材更新** to refresh `scene.json`.
3. Edit the script in the dock or open the project directory in Codex or Claude Code. Invoke `$broadcascript` or `/broadcascript` with your intended motion and a transcript matched to each narration file. **AIに依頼** copies a starter prompt.
4. Use **検証** to validate, **再生** to preview, **停止** to stop, and **録画** to start playback with recording. These actions save the script. External edits are reloaded when the editor is clean. Keep a copy of unsaved edits before reopening a conflicting file.

## Example

```js
const card = image("images/card.png");
card.position(50, 100);
card.fadeIn(0.4);
card.moveTo(850, 100, 7, "smooth");
audio("audio/music.wav").volume(0.2).play(true);
wait(0.5);
say("audio/001.mp3", "Welcome to the lab.");
say("audio/002.mp3", "Here is today's project.", { delay: 0.1 });
```

See the [scripting reference](skills/broadcascript/SKILL.md). The dock evaluates the script before playback. Animation calls schedule work without waiting. Speech advances the cursor by the clip length. Playback runs until the last finite action ends. Looping music does not extend the timeline.

## Recording and data

Use a dedicated scene collection with Studio Mode off and other outputs stopped. Check recording tracks, microphone, desktop audio and monitoring before recording. OBS may capture other active sources. The dock uses the current canvas, transition and recording profile. It temporarily adds media and can change existing scene items, including shared text. Do not edit those items during playback. An interrupted process cannot guarantee restoration. Real-time recording can drop frames.

The plugin sends no project data to an AI service. Project files include source names, IDs, transforms, relative media names and durations. External AI clients follow their own data settings and may transmit project content. Use trusted local media and review generated scripts. Scripts run in a QuickJS worker under a Windows AppContainer named Broadcascript.Script. No Node.js, network or filesystem APIs are provided to scripts. Source files and output share a 2 MiB message limit. The worker has a three-second timeout and a 64 MiB JavaScript heap. Media is decoded by the host. Long clips and large image sets can consume substantial memory during preparation.

## 日本語

OBS Studio 33以降のWindows x64版に対応します。OBSを終了し、ZIP内の `broadcascript` フォルダーを `%ProgramData%\obs-studio\plugins` に展開します。ポータブル版ではOBS直下の `plugins` に展開します。

1. OBSの「ドック」からBroadcascriptを開きます。「作品を開く / 作成」で空のフォルダーを選びます。
2. `images` にPNG・JPEG画像、`audio` にWAV・MP3音声を入れ、「素材更新」を押します。
3. 「AIに依頼」で依頼文をコピーします。CodexまたはClaude Codeで作品フォルダーを開き、依頼文に演出と音声ごとの原稿を添えます。エディタで直接編集することもできます。
4. 「検証」と「再生」で映像を確認します。マイクやデスクトップ音声の混入を防ぐため、録画トラックを確認してから「録画」を押します。

制作専用のシーンコレクションを使い、スタジオモードと他の出力を停止してください。再生中の素材変更を避けてください。AIに渡す作品フォルダーにはシーン名や素材名も含まれます。

## Build and license

Use Visual Studio 2022 x64, a recent Windows SDK and CMake 3.28 or later.

```powershell
cmake -S . -B build_x64 -G "Visual Studio 17 2022" -A x64
cmake --build build_x64 --config Release
ctest --test-dir build_x64 -C Release --output-on-failure
cmake --install build_x64 --config Release --prefix build_x64/package
```

Broadcascript, the original icon and the recorded demonstration are distributed under [GPL-2.0-or-later](LICENSE). Build files are adapted from [obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate). The worker includes [QuickJS-NG](https://github.com/quickjs-ng/quickjs) under the MIT license, included in the package. The plugin links to OBS, Qt and FFmpeg supplied with OBS. No paid features, mandatory external subscriptions or restricted media are bundled.
