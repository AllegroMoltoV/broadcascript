# Broadcascript

Optional AI chat sends your request, conversation, script, project text, images, video stills, file metadata and selected OBS item information to OpenAI after consent. It uses your own API key. OpenAI API charges apply. Editing, playback and recording work offline.

内蔵AIは任意です。初回同意後、依頼時に会話、スクリプト、プロジェクト内のテキスト、画像、動画の静止画、素材の基本情報、選択したOBSソースの情報をOpenAIに送ります。ご自身のAPIキーを使用し、API利用料金が発生します。編集・再生・録画をオフラインでも利用できます。

![Broadcascript](.soko-kun/logo.png)

A Windows x64 dock for OBS Studio 33 that plays a JavaScript timeline and records it with OBS. Animate screenshots, switch scenes, and play your own audio clips with or without captions. Includes project skills for Codex and Claude Code. The dock is in Japanese.

[![Broadcascript recording a video in OBS Studio](.soko-kun/image.gif)](https://youtu.be/sDZvakcQLuI)

[Watch the 30-second demo on YouTube · 約30秒の紹介動画をYouTubeで見る](https://youtu.be/sDZvakcQLuI)

## Installation

Before extracting the ZIP, verify its build provenance with GitHub CLI using `gh attestation verify broadcascript-windows-x64.zip --repo AllegroMoltoV/broadcascript --signer-workflow AllegroMoltoV/broadcascript/.github/workflows/windows.yml`. Check that the reported tag matches the release you chose.

Close OBS. Extract the Windows release ZIP under `%ProgramData%\obs-studio\plugins` or under `plugins` in a portable OBS installation. Keep the directory structure, including the isolated worker. The main module is `broadcascript/broadcascript.dll`. Restart OBS and open **Docks → Broadcascript**.

1. Create a project or open an existing folder containing main.js, images and audio.
2. Select existing OBS items in the Assets tab or drop local files into its file list. Use PNG/JPEG images and WAV/MP3 audio. Project text and video stills are available as AI references.
3. Edit main.js in the Script tab or your editor. The dock saves automatically and compares conflicting edits. For optional AI chat, configure a key in Settings. Press Ctrl+Enter to send. AI edits are saved automatically unless the script changed during the request. External Codex and Claude Code skills are included in new projects.
4. Play the script, check the preview and recording tracks, then record. Use the question mark button for [offline help](docs/help.md).

## Example

Use `audio("audio/music.wav").play()` for music or sound effects. Use `say()` to play an existing recording and display the supplied text as a caption. Broadcascript does not generate speech from text.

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

See the [scripting reference](skills/broadcascript/SKILL.md). The dock evaluates the script before playback. Animations and `play()` leave the timeline cursor in place. Each `say()` advances it by the clip length. Playback runs until the last finite action ends. Looping music does not extend the timeline.

## Recording and data

Use a dedicated scene collection with Studio Mode off and other outputs stopped. Check recording tracks, microphone, desktop audio and monitoring before recording. OBS may capture other active sources. The dock uses the current canvas, transition and recording profile. It temporarily adds media and can change existing scene items, including shared text. Do not edit those items during playback. An interrupted process cannot guarantee restoration. Real-time recording can drop frames.

The local API key is protected with Windows DPAPI. Project files include source names, IDs, transforms, relative media names and durations. External AI clients follow their own data settings and may transmit project content. Use trusted local media and review generated scripts. Scripts run in a QuickJS worker under a Windows AppContainer named Broadcascript.Script. No Node.js, network or filesystem APIs are provided to scripts. Source files and output share a 2 MiB message limit. The worker has a three-second timeout and a 64 MiB JavaScript heap. Media is decoded by the host. Long clips and large image sets can consume substantial memory during preparation.

## 日本語

Broadcascriptは、JavaScriptの台本に沿って画像を動かし、シーンを切り替え、用意した音声ファイルを再生するOBSプラグインです。BGMや効果音を字幕なしで流せます。`say()`を使うと、音声ファイルの再生に合わせて指定した字幕を表示できます。テキストから音声を生成する機能はありません。

OBS Studio 33以降のWindows x64版に対応します。OBSを終了し、ZIP内の `broadcascript` フォルダーを `%ProgramData%\obs-studio\plugins` に展開します。ポータブル版ではOBS直下の `plugins` に展開します。

1. OBSの「ドック」からBroadcascriptを開き、「新しいプロジェクトを作る」を選びます。
2. 「素材」で既存のOBSソースを選択します。画像や音声をファイル一覧にドロップして追加することもできます。
3. 「スクリプト」で直接編集すると、自動保存されます。「AIチャット」を使う場合、初期設定後にCtrl+Enterで依頼します。AIの変更は自動保存されます。依頼後の手動編集が優先されます。
4. 「再生」で映像と音声を確認し、「録画」で収録します。保存先と形式にはOBSの設定を使います。

制作専用のシーンコレクションを使い、スタジオモードと他の出力を停止してください。マイクやデスクトップ音声の混入を防ぐため、録音トラックを確認してください。共有ソースの音量や本文の変更が他のシーンにも反映されます。

「?」から[操作方法とコマンド一覧](docs/help.md)を開けます。

## Build and license

Use Visual Studio 2022 x64, a recent Windows SDK and CMake 3.28 or later.

```powershell
cmake -S . -B build_x64 -G "Visual Studio 17 2022" -A x64
cmake --build build_x64 --config Release
ctest --test-dir build_x64 -C Release --output-on-failure
cmake --install build_x64 --config Release --prefix build_x64/package
```

Broadcascript, the original icon and the recorded demonstration are distributed under [GPL-2.0-or-later](LICENSE). Build files are adapted from [obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate). The worker includes [QuickJS-NG](https://github.com/quickjs-ng/quickjs) under the MIT license, included in the package. The plugin links to OBS, Qt and FFmpeg supplied with OBS. No paid features, mandatory external subscriptions or restricted media are bundled.
