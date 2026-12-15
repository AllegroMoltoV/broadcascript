# Broadcascript

Broadcascriptは、OBS Studioを動画制作ツールに変える無料のプラグインです。画像の動き、シーンの切り替え、音声の再生、字幕の表示などをJavaScriptで記述し、OBS上で再生・録画できます。内蔵AIに自然言語で演出を依頼することもできます。

[ダウンロード](https://github.com/AllegroMoltoV/broadcascript/releases/latest) · [English](#english)

Windows x64版のOBS Studio 33以降に対応しています。OBSの表示言語が日本語の場合、操作画面とヘルプを日本語で表示し、内蔵AIにも日本語で回答を依頼します。その他の言語では英語を使います。

内蔵AIを使う場合のみ、ご自身のOpenAI APIキーと利用料金が必要です。同意後、依頼時に会話、スクリプト、プロジェクト内のテキスト・画像・動画の静止画、素材の情報、選択したOBSソースの情報をOpenAIに送ります。スクリプトの編集、再生、録画はオフラインで行えます。

入力中の依頼文をプロジェクトごとに暗号化し、このPCのOBS設定フォルダーに保存します。再び開くと入力欄に戻ります。自動送信はありません。

![Broadcascriptで紹介動画を録画している様子](.soko-kun/image.gif)

以下は、Broadcascriptを使って制作した動画の例です。

[▶ Broadcascriptの紹介動画をYouTubeで見る](https://youtu.be/sDZvakcQLuI) · 約30秒

## AIの利用料金の目安

2026年12月14日、開発者が約30秒の紹介動画を2回制作しました。内蔵AIに画像の動きや字幕の調整を依頼し、プレビューを見ながら修正を重ねました。

| 項目 | 初回 | 2回目 |
| --- | ---: | ---: |
| 制作時間 | 約29分 | 約23分 |
| OpenAI APIへのリクエスト回数 | 16回 | 8回 |
| OpenAI API利用料の試算 | 約0.13米ドル | 約0.08米ドル |

実際の依頼例を2つ紹介します。

> 字幕の背景に角丸黒背景透明度50%

> カット2 カット3 は該当箇所をズームで止めの絵にしてほしい

制作時間は、AIに初めて依頼してから録画が終わるまでの経過時間です。事前の素材準備と、公開用にBGMを追加して録り直した時間を含みません。

利用料は、各制作時間帯のGPT-6.1 Terraの利用量と[OpenAIの公式料金表](https://developers.openai.com/api/docs/pricing)から試算しました。音声生成などの外部サービスの費用を除いています。同じ長さの動画でも、素材の量や依頼内容、修正回数によって料金が変わります。

## インストール

1. OBSを終了し、[最新版](https://github.com/AllegroMoltoV/broadcascript/releases/latest)の `broadcascript-windows-x64.zip` をダウンロードします。
2. ZIP内の `broadcascript` フォルダーを丸ごと `%ProgramData%\obs-studio\plugins` に展開します。ポータブル版の展開先はOBS直下の `plugins` です。
3. OBSを起動し、「ドック」から「Broadcascript」を開きます。

## 最初の動画を作る

### 素材の準備

「新しいプロジェクトを作る」を選び、「素材」に画像や音声を追加します。映像や音声の素材には次のものを使えます。

- PNG・JPEGの画像ファイル
- WAV・MP3の音声ファイル
- 「OBSから選択」で指定した既存のOBSソース

### スクリプトの作成

スクリプトは、画像を表示する順番や音声を流すタイミングを指定するJavaScriptファイルです。「AIチャット」で作成を依頼する方法と、「スクリプト」で直接書く方法があります。

たとえば、タイトル画像 `title.png`、設定画面の画像 `settings.png`、録音したセリフ `intro.mp3` を追加します。「AIチャット」を使う場合、「設定」でAPIキーを登録し、次の依頼をCtrl+Enterで送ります。

> title.pngを表示して、intro.mp3を再生して。「設定画面を開きます」と字幕を出して、音声が終わったらsettings.pngに切り替えて2秒間表示して。

同じ演出を直接書く場合、「スクリプト」タブに次のコードを貼り付けます。

```js
const title = image("images/title.png");
title.show();
say("audio/intro.mp3", "設定画面を開きます");
title.hide();
image("images/settings.png").show();
wait(2);
```

`say()` は音声ファイルを再生し、その間だけ指定した字幕を表示します。字幕から音声を生成する機能はありません。BGMや効果音を字幕なしで流すには、`audio("audio/music.wav").play()` のように書きます。

### プレビューと録画

「再生」で画面の切り替わりと音量を確認してください。スクリプトの変更は自動保存されます。外部エディタで `main.js` を保存した場合も、次の再生に反映されます。

録画前にスタジオモードを解除し、ほかの出力を停止します。マイクやデスクトップ音声が混ざらないように録音トラックを確認してください。「録画」を押すとスクリプトの先頭から収録し、最後の演出が終わると録画が止まります。保存先と形式にはOBSの録画設定を使います。

共有ソースの音量やテキストを変更すると、ほかのシーンにも反映されます。制作専用のシーンコレクションを使ってください。

画像の移動やフェード、BGMのループ再生などの例は、ドックの「?」から開ける[操作方法とコマンド一覧](docs/help.md)にあります。

## English

Turn OBS Studio into a video creation tool. Script animations, scene changes, audio playback, and captions with JavaScript or built-in AI chat.

[Watch the 30-second demo made with Broadcascript](https://youtu.be/sDZvakcQLuI) · [Download for Windows x64](https://github.com/AllegroMoltoV/broadcascript/releases/latest)

Requires OBS Studio 33 or later on Windows x64. The dock and [help](docs/help.en.md) use Japanese when OBS is set to Japanese and English otherwise. AI Chat requests replies in the same language as the dock.

Optional AI chat sends your request, conversation, script, project text, images, video stills, file metadata and selected OBS item information to OpenAI after consent. It uses your own API key. OpenAI API charges apply. Editing, playback and recording work offline.

### AI chat costs

On December 14, 2026, the developer made two versions of the 30-second demo. Requests included adding a translucent black background with rounded corners to captions and holding a close-up of the relevant area in shots 2 and 3.

| Metric | First attempt | Second attempt |
| --- | ---: | ---: |
| Elapsed time | About 29 minutes | About 23 minutes |
| OpenAI API requests | 16 | 8 |
| Estimated OpenAI API cost | $0.13 | $0.08 |

Elapsed time runs from the first AI request to the end of recording. It excludes advance asset preparation and the later recording with background music for YouTube.

Estimates use GPT-6.1 Terra usage during each session and [OpenAI’s published rates](https://developers.openai.com/api/docs/pricing). They exclude other services such as voice generation. Costs vary with the assets, prompts, and number of revisions, even for videos of the same length.

### Installation and recording

Before extracting the ZIP, verify its build provenance with GitHub CLI using `gh attestation verify broadcascript-windows-x64.zip --repo AllegroMoltoV/broadcascript --signer-workflow AllegroMoltoV/broadcascript/.github/workflows/windows.yml`. Check that the reported tag matches the release you chose.

Close OBS. Extract the Windows release ZIP under `%ProgramData%\obs-studio\plugins` or under `plugins` in a portable OBS installation. Keep the directory structure, including the isolated worker. The main module is `broadcascript/broadcascript.dll`. Restart OBS and open **Docks → Broadcascript**.

1. Create a project or open an existing folder containing main.js, images and audio.
2. Select existing OBS items in the Assets tab or drop local files into its file list. Use PNG/JPEG images and WAV/MP3 audio. Project text and video stills are available as AI references.
3. Edit main.js in the Script tab or your editor. The dock saves automatically and compares conflicting edits. For optional AI chat, configure a key in Settings. Press Ctrl+Enter to send. AI edits are saved automatically unless the script changed during the request. External Codex and Claude Code skills are included in new projects.
4. Play the script, check the preview and recording tracks, then record. Use the question mark button for [offline help](docs/help.en.md).

### Scripting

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

### Recording and data

Use a dedicated scene collection with Studio Mode off and other outputs stopped. Check recording tracks, microphone, desktop audio and monitoring before recording. OBS may capture other active sources. The dock uses the current canvas, transition and recording profile. It temporarily adds media and can change existing scene items, including shared text. Do not edit those items during playback. An interrupted process cannot guarantee restoration. Real-time recording can drop frames.

Windows DPAPI protects the API key and unsent drafts in the local OBS settings folder. Each project has its own draft. Reopening the project restores it without sending it.

Project files include source names, IDs, transforms, relative media names and durations. External AI clients follow their own data settings and may transmit project content. Use trusted local media and review generated scripts. Scripts run in a QuickJS worker under a Windows AppContainer named Broadcascript.Script. No Node.js, network or filesystem APIs are provided to scripts. Source files and output share a 2 MiB message limit. The worker has a three-second timeout and a 64 MiB JavaScript heap. Media is decoded by the host. Long clips and large image sets can consume substantial memory during preparation.

## Build and license

Use Visual Studio 2022 x64, a recent Windows SDK and CMake 3.28 or later.

```powershell
cmake -S . -B build_x64 -G "Visual Studio 17 2022" -A x64
cmake --build build_x64 --config Release
ctest --test-dir build_x64 -C Release --output-on-failure
cmake --install build_x64 --config Release --prefix build_x64/package
```

Broadcascript, the original icon and the recorded demonstration are distributed under [GPL-2.0-or-later](LICENSE). Build files are adapted from [obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate). The worker includes [QuickJS-NG](https://github.com/quickjs-ng/quickjs) under the MIT license, included in the package. The plugin links to OBS, Qt and FFmpeg supplied with OBS. No paid features, mandatory external subscriptions or restricted media are bundled.

[Release notes / 更新履歴](https://github.com/AllegroMoltoV/broadcascript/releases)
