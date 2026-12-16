# Broadcascript

Broadcascriptは、OBS Studioを動画制作ツールに変える無料のプラグインです。画像の動き、シーンの切り替え、音声の再生、字幕の表示などをJavaScriptで記述し、OBS上で再生・録画できます。

[Claude Code や Codex に演出を伝えて、プロジェクトの `main.js` を直接編集してもらえます](#外部ツールでのスクリプト編集)。Broadcascript に API キーを登録する必要はありません。自分で書くなら、OBS の「スクリプト」タブや普段のエディタを使えます。OBS の中で演出を相談したいときは、内蔵の「AIチャット」も使えます。

[ダウンロード](https://github.com/AllegroMoltoV/broadcascript/releases/latest) · [English](#english)

Windows x64版のOBS Studio 33以降に対応しています。OBSの表示言語が日本語の場合、操作画面とヘルプを日本語で表示し、内蔵AIにも日本語で回答を依頼します。その他の言語では英語を使います。

内蔵 AI の利用には、ご自身の OpenAI API キーと利用料金が必要です。同意後、依頼時に会話、スクリプト、プロジェクト内のテキスト・画像・動画の静止画、素材の情報、選択したOBSソースの情報をOpenAIに送ります。スクリプトの編集、再生、録画はオフラインで行えます。

入力中の依頼文をプロジェクトごとに暗号化し、このPCのOBS設定フォルダーに保存します。再び開くと入力欄に戻ります。自動送信はありません。

![Broadcascriptで紹介動画を録画している様子](.soko-kun/image.gif)

## Broadcascript の制作例

- [Broadcascript の紹介動画を YouTube で見る](https://youtu.be/sDZvakcQLuI) · 約 30 秒。内蔵の「AIチャット」に画像の動きと字幕の調整を依頼し、OBS でプレビューしながら仕上げました。
- あれぐろもるとの活動を紹介する 34 秒の予告編では、Codex が素材と `main.js` を直接編集しました。鍵盤と背景の星を逆方向に動かし、ゲームの場面では心音の間隔を徐々に縮めました。内蔵 AI を使わずに OBS で再生・録画しました。

## 内蔵 AI の利用料金の目安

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

「新しいプロジェクトを作る」を選び、「素材」の「ファイルを追加」で画像、音声、動画を選びます。映像や音声の素材には次のものを使えます。

- PNG・JPEGの画像ファイル
- WAV・MP3の音声ファイル
- MP4の動画ファイル
- 「OBSから選択」で指定した既存のOBSソース

MP4を追加すると、OBSに登録せずに再生できます。たとえば、`clip.mp4`の冒頭を3秒間再生するには、スクリプトに次の2行を書きます。

```js
source("videos/clip.mp4").play();
wait(3);
```

既存のOBSソースを使う場合、「OBSから選択」で対象を選び、「選択を反映」を押します。

### 外部ツールでのスクリプト編集

OBS の「スクリプト」タブと外部ツールで、同じ `main.js` を編集できます。新しく作成したプロジェクトには、Claude Code と Codex 向けの Broadcascript スキルが入っています。

1. [素材の準備](#素材の準備)に沿って、画像を 1 枚追加したプロジェクトを開いておきます。
2. ドック上部のプロジェクト名をクリックし、「プロジェクトフォルダーを開く」を選びます。
3. Claude Code または Codex でそのフォルダーを開き、次のように依頼します。

   > Broadcascript のスキルを使って、`scene.json` と `main.js` を読んでください。追加した画像を 1.5 秒かけてフェードインさせてください。開始と同時にゆっくり左へ動かし、最後まで一定の速さで移動させてください。全体を 5 秒にして、`main.js` だけを更新してください。

4. OBS の「スクリプト」タブで変更を確認し、「再生」を押します。動きを調整したいときは、同じツールに「移動距離を半分にして」と続けて依頼できます。
5. [プレビューと録画](#プレビューと録画)に進みます。

`scene.json` は Broadcascript が書き出す素材と選択済み OBS ソースの一覧です。スクリプトで使うファイル名やソースの識別キーを調べるときに参照します。外部ツールがプロジェクトの内容を送信する場合があります。利用前に各ツールの利用条件とデータ送信の設定を確認してください。

外部ツールで `main.js` を UTF-8 で保存すると OBS の表示が自動で更新されます。OBS 側の編集は自動保存されます。両方の変更が重なった場合、比較画面で採用する内容を選びます。再生・録画中の変更は次の再生から反映されます。

### OBS でのスクリプト作成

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

### 配信中の演出と録画

配信前に「再生」で画面の切り替わりと音量を確認してください。配信中に「再生」を押すと、視聴者にも映像と音声が届きます。例えば、終わりの挨拶に合わせてロゴを動かすには「ループ再生」をオンにし、挨拶が済んだら「停止」を押します。配信中の録画は OBS 本体で操作します。

普段は演出が終わると元のシーンと配置に戻ります。配信の最後にエンディング画面を残すには、「再生終了・停止時の画面を維持する」をオンにしてください。「元のシーンと配置に戻す」でいつでも戻せます。戻し忘れても、配信と録画が両方止まると自動で戻ります。

動画を 1 回分だけ収録するには、「ループ再生」とスタジオモードをオフにし、ほかの出力を停止します。マイクやデスクトップ音声が混ざらないように録音トラックを確認してください。「録画」を押し、OBS の録画設定に基づく保存先と形式を確認します。「録画開始」を押すとスクリプトの先頭から収録し、最後の演出が終わると録画が止まります。

共有ソースの音量やテキストを変更すると、ほかのシーンにも反映されます。制作専用のシーンコレクションを使ってください。

画像の移動やフェード、BGMのループ再生などの例は、ドックの「?」から開ける[操作方法とコマンド一覧](docs/help.md)にあります。

## English

Turn OBS Studio into a video creation tool. Use JavaScript to animate images, change scenes, play audio and display captions.

[Ask Claude Code or Codex to edit your project’s `main.js` directly](#edit-project-files-outside-obs). You can leave the API key in Broadcascript unset. You can also write the script yourself in the Script tab or your usual editor, or ask the built-in AI Chat to make changes.

[Download for Windows x64](https://github.com/AllegroMoltoV/broadcascript/releases/latest)

### Made with Broadcascript

- In the [30-second demo on YouTube](https://youtu.be/sDZvakcQLuI), the creator used the built-in AI Chat to adjust image movement and captions.
- For a 34-second trailer about Allegro Molto, Codex edited the assets and `main.js` directly. Piano keys and stars move in opposite directions, and a heartbeat speeds up during a game sequence. The creator previewed and recorded the trailer in OBS without using AI Chat.

Requires OBS Studio 33 or later on Windows x64. The dock and [help](docs/help.en.md) use Japanese when OBS is set to Japanese and English otherwise. AI Chat requests replies in the same language as the dock.

Optional AI chat sends your request, conversation, script, project text, images, video stills, file metadata and selected OBS item information to OpenAI after consent. It uses your own API key. OpenAI API charges apply. Editing, playback and recording work offline.

### Built-in AI Chat costs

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

1. Create a project or open an existing folder containing `main.js`, `images` and `audio`.
2. In Assets, drop PNG/JPEG images, WAV/MP3 audio and MP4 videos into the file list. To play the first three seconds of a project MP4, use `source("videos/clip.mp4").play(); wait(3);`. For existing scene items, click Choose from OBS, select the items and click Apply selection. Project text and video stills are available as AI references.
3. Edit `main.js` in the Script tab or [edit the file outside OBS](#edit-project-files-outside-obs). For optional AI Chat, configure a key in Settings. Press Ctrl+Enter to send. AI edits are saved automatically unless the script changed during the request.
4. Click Play to preview the result before going live. Check the recording tracks, then click Record. Confirm the folder and format and click Start recording. Use the question mark button for [offline help](docs/help.en.md).

### Edit project files outside OBS

The Script tab shows the same `main.js` you edit outside OBS. New projects include a Broadcascript skill for both Claude Code and Codex.

1. Start with [a project containing one image](#installation-and-recording).
2. Click the project name at the top of the dock and choose Open project folder.
3. Open that folder in Claude Code or Codex and try this request.

   > Use the Broadcascript skill. Read `scene.json` and `main.js`. Fade the image in over 1.5 seconds. Start moving it slowly to the left immediately and keep it moving at a constant speed for the full five seconds. Edit only `main.js`.

4. Review the changes in the Script tab and click Play. To refine the shot, ask the same tool to halve the distance the image travels.
5. Check the recording tracks, click Record and confirm the recording settings.

Broadcascript writes the asset list and selected OBS item keys to `scene.json`. Use it as a reference when editing `main.js`. External tools have their own terms and data settings.

You can also edit `main.js` in your usual editor. Save it as UTF-8 and OBS will reload it automatically. The Script tab saves edits automatically. If both versions change, compare them in OBS and choose which to keep. Edits made during playback or recording take effect on the next run.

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

### Live playback

When you click Play while live, viewers see and hear the performance. Enable Loop to animate your logo throughout your closing remarks, then click Stop. OBS keeps streaming and recording. Use the OBS Controls dock to manage recordings while live.

By default, the original scene and layout return when the script stops. To leave your closing screen visible, enable Keep screen on finish or stop. Click Restore scene and layout to return at any time. If you leave it up while live, Broadcascript restores the layout once streaming and recording have both stopped.

### Recording and data

To record one pass with Broadcascript, turn off Loop and Studio Mode and stop other outputs. Use a dedicated scene collection. Check recording tracks, microphone, desktop audio and monitoring before recording. OBS may capture other active sources. The dock uses the current canvas, transition and recording profile. It temporarily adds media and can change existing scene items, including shared text. Do not edit those items during playback. An interrupted process cannot guarantee restoration. Real-time recording can drop frames.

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
