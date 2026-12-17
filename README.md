# Broadcascript

[![a11v lab](https://a11v.dev/badge.svg)](https://a11v.dev/broadcascript)

Make your broadcast scriptable.

![A live trip into orbit on Piano Bar Molto / ピアノBar♪もるとの配信中に宇宙に飛び出す様子](assets/piano-bar.gif)

[English](#english) · [日本語](#日本語)

Also listed on [Plugin Soko-kun](https://soko-kun.a11v.dev/plugins/allegromoltov/broadcascript?lang=en). / [配信プラグイン倉庫くん](https://soko-kun.a11v.dev/plugins/allegromoltov/broadcascript) にも掲載しています。

## English

Broadcascript is a free plugin that turns OBS Studio into a scriptable, real-time video engine.

Much like scripting a cutscene in a game, you can choreograph source animations, scene changes, audio, and captions with JavaScript. OBS renders everything in real time, whether you're producing a video or streaming live.

[Download for Windows x64](https://github.com/AllegroMoltoV/broadcascript/releases/latest)

Requires OBS Studio 33 or later on Windows x64. The dock and [help](docs/help.en.md) appear in Japanese when OBS is set to Japanese and in English otherwise.

During a Piano Bar Molto livestream, the host took a seven-second trip into orbit without pausing the conversation. As Earth appears in the background and the instruments move in the foreground, the avatar’s expression continues to change in real time. When the sequence ends, Broadcascript automatically restores the original scene and layout.

Clicking Play in Broadcascript on the right starts the sequence in OBS on the left. In the GIF, the stream preview shows the same sequence a few seconds later due to broadcast delay.

### What you can do

- Move avatars and backgrounds in your live scene.
- Switch images and play sound effects on a musical cue.
- Show captions for the duration of a recorded line.
- Loop a logo animation through your closing remarks and hold the final frame.

You can also describe the effect you want and ask the built-in AI Chat to write or revise the script.

### Broadcascript and Broadcasteract

Both plugins use JavaScript in OBS. In the Piano Bar Molto example, the script sets the timing of the trip into orbit before playback. In [Dodge It!](https://youtu.be/xjeEChTD8cA), the game checks whether your avatar covers the center of the target when the ring closes.

| Plugin | How it works |
| --- | --- |
| Broadcascript — Make your broadcast scriptable. | Runs JavaScript before playback to build a timeline, then plays the sequence in OBS. |
| [Broadcasteract](https://github.com/AllegroMoltoV/broadcasteract) — Make your broadcast interactive. | Runs JavaScript repeatedly during play to update the game in response to live input. |

### Made with Broadcascript

[Watch the 30-second introduction on YouTube](https://youtu.be/sDZvakcQLuI)

The creator used Broadcascript to make this video, previewing each change in OBS and asking AI Chat to adjust image movement and captions.

The creator also used Broadcascript to make a 34-second trailer showcasing Allegro Molto’s work.

[Watch the Allegro Molto trailer on YouTube](https://youtu.be/mbBeUTEdIFE)

In the trailer, the piano keys and the stars behind them move in opposite directions to create a sense of depth. During a game sequence, a heartbeat gradually speeds up to build tension.

### Installation

1. Close OBS and download `broadcascript-windows-x64.zip` from the [latest release](https://github.com/AllegroMoltoV/broadcascript/releases/latest).
2. Extract the entire `broadcascript` folder to `%ProgramData%\obs-studio\plugins`. For portable OBS, use the `plugins` folder in the OBS directory. Keep `broadcascript/broadcascript.dll` and the script worker in their original locations.
3. Start OBS and open Docks → Broadcascript.

<details>
<summary>Verify the downloaded ZIP (optional)</summary>

Before extracting the ZIP, run this GitHub CLI command in the download folder. Check that verification succeeds and the reported tag matches the release you chose.

```powershell
gh attestation verify broadcascript-windows-x64.zip --repo AllegroMoltoV/broadcascript --signer-workflow AllegroMoltoV/broadcascript/.github/workflows/windows.yml
```

</details>

### Getting started

![Recording the introduction in OBS with Broadcascript](assets/recording.gif)

Try moving an image before going live. No API key is required. Turn off Studio Mode and stop recording, the virtual camera and the replay buffer.

1. Click New project in the Broadcascript dock.
2. In Assets, click Add files and choose a PNG.
3. In Script, paste the code below and replace `title.png` with your file name.
4. Click Play. The image appears near the top left and starts moving right after one second.

```js
const title = image("images/title.png");
title.position(40, 40).show();
wait(1);
title.moveTo(400, 40, 2, "smooth");
wait(3);
```

You can also add JPEG images, WAV or MP3 audio, and MP4 videos. To animate an existing scene item, click Choose from OBS in Assets, select the item and click Apply selection.

You can play MP4 files without registering them as OBS sources. This example plays the first three seconds of `clip.mp4`.

```js
source("videos/clip.mp4").play();
wait(3);
```

### Writing scripts

#### Write your own

The Script tab and your usual editor share the same `main.js` file. Save it as UTF-8 and OBS will reload it automatically. The Script tab saves edits automatically. If both versions change, compare them in OBS and choose which to keep. Edits made during playback or recording take effect on the next run.

Add `title.png`, `settings.png` and `intro.mp3` to follow this example. The image changes when the audio clip ends.

```js
const title = image("images/title.png");
title.show();
say("audio/intro.mp3", "Let’s open Settings.");
title.hide();
image("images/settings.png").show();
wait(2);
```

`say()` plays an existing recording and displays the supplied caption for the duration of the clip. Broadcascript does not generate speech from text. Use `audio("audio/music.wav").play()` for music or sound effects without captions.

Broadcascript evaluates the script before playback. Animations and `play()` leave the timeline cursor in place. Each `say()` advances it by the clip length. Playback ends when the last finite action finishes. Looping music does not extend the timeline.

See the [scripting reference](skills/broadcascript/SKILL.md). Click the question mark in the dock for [offline help](docs/help.en.md), including examples of moving and fading images and looping music.

#### Ask AI Chat

Review [costs and data handling](#ai-chat-costs-and-data-handling), then enter your OpenAI API key in Settings. To try the same example, send this request in AI Chat with Ctrl+Enter.

> Show title.png and play intro.mp3 with the caption “Let’s open Settings.” When the audio ends, switch to settings.png for two seconds.

Once the script is updated, click Play to preview it.

#### Edit with Claude Code or Codex

New projects include a Broadcascript skill for both tools. You can ask either tool to write or revise a script without registering an API key in Broadcascript.

1. Open the project with one image from [Getting started](#getting-started).
2. Click the project name at the top of the dock and choose Open project folder.
3. Open that folder in Claude Code or Codex and try this request.

   > Use the Broadcascript skill. Read `scene.json` and `main.js`. Fade the image in over 1.5 seconds. Start moving it slowly to the left immediately and keep it moving at a constant speed for the full five seconds. Edit only `main.js`.

4. Review the changes in the Script tab and click Play. To refine the shot, ask the same tool to halve the distance the image travels.

Broadcascript writes the asset list and selected OBS item keys to `scene.json`. Look up file names and keys there when editing `main.js`. External tools may send project data to their providers. Check each tool’s terms and data sharing settings before use.

### Live playback and recording

Before streaming, click Play to check timing and volume. When you click Play while live, viewers see and hear the performance. Enable Loop to animate your logo throughout your closing remarks, then click Stop. Use the OBS Controls dock to manage recordings while live.

By default, the original scene and layout return when the script stops. To leave your closing screen visible, enable Keep screen on finish or stop. Click Restore scene and layout to return at any time. If you leave it up while live, Broadcascript restores the layout once streaming and recording have both stopped.

Starting a recording in OBS during an offline preview stops the script. To record one pass, turn off Loop and Studio Mode and stop other outputs. Click Record in Broadcascript, check the destination and format, then click Start recording. Recording starts at the beginning of the script and stops after the last action.

OBS uses the current canvas, transition, recording profile and audio tracks. Check your microphone and desktop audio before recording. Changes to shared volume or text settings affect other scenes. Use a dedicated scene collection for video production.

Broadcascript temporarily adds media and changes existing scene items. Avoid editing those items during playback. An interruption can prevent layout restoration. Real-time recording can drop frames.

### AI Chat costs and data handling

AI Chat requests replies in the same language as the dock. It requires your own OpenAI API key and incurs usage charges. With your consent, each request sends the conversation, script, project text, images, video stills, asset metadata and selected OBS source information to OpenAI. You can edit, play and record scripts offline.

Broadcascript uses Windows DPAPI to encrypt your API key and unsent drafts in the OBS settings folder on this PC. Reopening a project restores its draft without sending it.

Project files include source names, IDs, transforms, relative media names and durations. External AI clients follow their own data settings and may transmit project content. Use trusted local media and review generated scripts.

Scripts run in an isolated QuickJS worker in a Windows AppContainer named `Broadcascript.Script`. They cannot use Node.js, the network or the filesystem. Messages carrying the script or its output are limited to 2 MiB. The worker has a three-second timeout and a 64 MiB JavaScript heap. The host decodes media, so long clips and large image sets can consume substantial memory during preparation.

#### Time and cost of making the introduction

On December 14, 2026, the developer made two versions of the roughly 30-second introduction. The developer asked AI Chat to adjust image movement and captions, previewing each revision in OBS.

| Metric | First attempt | Second attempt |
| --- | ---: | ---: |
| Elapsed time | About 29 minutes | About 23 minutes |
| OpenAI API requests | 16 | 8 |
| Estimated OpenAI API cost | $0.13 | $0.08 |

Here are two of the requests translated from Japanese.

> Give the captions a rounded black background with 50% opacity.

> For shots 2 and 3, zoom in on the relevant area and hold the shot.

Elapsed time runs from the first AI request to the end of recording. It excludes advance asset preparation and the later recording with background music for YouTube.

Estimates use GPT-6.1 Terra usage during each session and [OpenAI’s published rates](https://developers.openai.com/api/docs/pricing). They exclude other services such as voice generation. Costs vary with the assets, prompts, and number of revisions, even for videos of the same length.

### Build

Use Visual Studio 2022 x64, a recent Windows SDK and CMake 3.28 or later.

```powershell
cmake -S . -B build_x64 -G "Visual Studio 17 2022" -A x64
cmake --build build_x64 --config Release
ctest --test-dir build_x64 -C Release --output-on-failure
cmake --install build_x64 --config Release --prefix build_x64/package
```

### License

Broadcascript, the original icon and the creator’s two recorded demonstrations (`assets/piano-bar.gif` and `assets/recording.gif`) are distributed under [GPL-2.0-or-later](LICENSE). The smaller copy of the livestream demo in `.soko-kun/image.gif` uses the same license.

Build files are adapted from [obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate). The worker includes [QuickJS-NG](https://github.com/quickjs-ng/quickjs) under the MIT license, included in the package. The plugin links to OBS, Qt and FFmpeg supplied with OBS. No paid features, mandatory external subscriptions or restricted media are bundled.

### Release notes

[View releases on GitHub](https://github.com/AllegroMoltoV/broadcascript/releases)

## 日本語

Broadcascript は、OBS Studio を映像制作のためのスクリプトエンジンに変える無料のプラグインです。

ゲームのカットシーンを作るように、ソースの動きやシーンの切り替え、音声や字幕のタイミングを JavaScript で記述できます。OBS がリアルタイムに映像を生成するため、動画制作にもライブ配信にも活用できます。

[ダウンロード](https://github.com/AllegroMoltoV/broadcascript/releases/latest)

Windows x64 版の OBS Studio 33 以降に対応しています。OBS の表示言語が日本語なら、操作画面と[ヘルプ](docs/help.md)も日本語で表示します。それ以外の言語では英語で表示します。

「ピアノBar♪もると」の配信中に、話しながら 7 秒間だけ宇宙に飛び出す演出を試しました。背後に地球が現れ、手前で計器が動く間も、アバターの表情はリアルタイムで変わります。演出が終わると、自動で元の状態に戻ります。

右の Broadcascript で「再生」を押すと、左の OBS で演出が始まります。※配信に少しラグがあるため、GIF では同じ映像が数秒遅れて届いています。

### できること

- 配信中のシーンで立ち絵や背景を動かす
- 曲のサビに合わせて画像を切り替え、効果音を鳴らす
- 録音したセリフを再生し、その間だけ字幕を表示する
- 挨拶が終わるまでロゴのアニメーションを繰り返し、最後の画面を残す

内蔵の「AIチャット」に作りたい演出を伝えて、スクリプトの作成や修正を依頼することもできます。

### Broadcascript と Broadcasteract

どちらも OBS で JavaScript を使います。ピアノBar♪もるとの例では、宇宙へ飛び出すタイミングを再生前に決めます。[Dodge It!](https://youtu.be/xjeEChTD8cA) では、輪が縮み切ったとき、アバターが照準の中心に重なっていると当たります。

| プラグイン | 仕組み |
| --- | --- |
| Broadcascript — Make your broadcast scriptable. | 再生前に JavaScript を実行し、作成したタイムラインに沿って OBS で演出を再生します。 |
| [Broadcasteract](https://github.com/AllegroMoltoV/broadcasteract) — Make your broadcast interactive. | ゲーム中に JavaScript を繰り返し実行し、その時点の入力に応じてゲームの状態を更新します。 |

### 制作例

[約 30 秒の紹介動画を YouTube で見る](https://youtu.be/sDZvakcQLuI)

この動画も Broadcascript で制作しました。内蔵 AI に画像の動きと字幕の調整を依頼し、OBS でプレビューしながら仕上げました。

また、あれぐろもるとの活動を紹介する 34 秒の予告編も Broadcascript で制作しました。

[あれぐろもるとの予告編を YouTube で見る](https://youtu.be/mbBeUTEdIFE)

この動画では、鍵盤と背景の星を逆方向に動かして奥行きを出しました。ゲームの場面では、心音の間隔を少しずつ縮めて緊張感を出しています。

### インストール

1. OBS を終了し、[最新版](https://github.com/AllegroMoltoV/broadcascript/releases/latest)の `broadcascript-windows-x64.zip` をダウンロードします。
2. ZIP 内の `broadcascript` フォルダーを丸ごと `%ProgramData%\obs-studio\plugins` に展開します。ポータブル版の展開先は OBS 直下の `plugins` です。`broadcascript/broadcascript.dll` とスクリプト実行用のファイルの配置を変えずに使います。
3. OBS を起動し、「ドック」から「Broadcascript」を開きます。

<details>
<summary>ダウンロードした ZIP の来歴を確認する (任意)</summary>

ZIP を展開する前に、保存先のフォルダーで次の GitHub CLI コマンドを実行します。検証の成功と、表示されたタグが選んだリリースと一致することを確認してください。

```powershell
gh attestation verify broadcascript-windows-x64.zip --repo AllegroMoltoV/broadcascript --signer-workflow AllegroMoltoV/broadcascript/.github/workflows/windows.yml
```

</details>

### 基本操作

![Broadcascriptで紹介動画を録画している様子](assets/recording.gif)

最初に、画像を 1 枚動かしてみましょう。API キーは不要です。配信前にスタジオモードを解除し、録画、仮想カメラ、リプレイバッファーを停止します。

1. ドックで「新しいプロジェクトを作る」を選びます。
2. 「素材」タブの「ファイルを追加」で PNG 画像を 1 枚選びます。
3. 「スクリプト」タブに次のコードを貼り付け、`title.png` を追加した画像のファイル名に置き換えます。
4. 「再生」を押します。画像が左上に現れ、1 秒後に右へ動き始めます。

```js
const title = image("images/title.png");
title.position(40, 40).show();
wait(1);
title.moveTo(400, 40, 2, "smooth");
wait(3);
```

JPEG 画像、WAV・MP3 音声、MP4 動画も追加できます。配信画面の既存のソースを動かすには、「素材」タブの「OBSから選択」で対象を選び、「選択を反映」を押します。

MP4 は OBS に登録せずに再生できます。次の例では、追加した `clip.mp4` の冒頭を 3 秒間再生します。

```js
source("videos/clip.mp4").play();
wait(3);
```

### スクリプトの作成方法

#### 自分で書く

「スクリプト」タブと普段のエディタで同じ `main.js` を編集できます。OBS での編集は自動保存されます。外部で UTF-8 形式で保存すると、OBS の表示も更新されます。変更が重なった場合、比較画面で採用する内容を選びます。再生・録画中の変更は次の再生から反映されます。

例えば、タイトル画像 `title.png`、設定画面の画像 `settings.png`、録音したセリフ `intro.mp3` を追加すると、次のスクリプトで音声の終了に合わせて画面を切り替えられます。

```js
const title = image("images/title.png");
title.show();
say("audio/intro.mp3", "設定画面を開きます");
title.hide();
image("images/settings.png").show();
wait(2);
```

`say()` は音声ファイルを再生し、その間だけ指定した字幕を表示します。字幕から音声を生成する機能はありません。BGMや効果音を字幕なしで流すには、`audio("audio/music.wav").play()` のように書きます。

Broadcascript は再生前にスクリプトを実行します。アニメーションや `play()` を指定しても、タイムライン上の現在時刻は進みません。`say()` を呼ぶと音声の長さだけ進みます。終了時刻のある操作がすべて終わると再生が止まります。BGM のループ再生で演出の長さは延びません。

[スクリプトのリファレンス](skills/broadcascript/SKILL.md)を参照してください。画像の移動やフェード、BGMのループ再生などの例は、ドックの「?」から開ける[操作方法とコマンド一覧](docs/help.md)にあります。

#### 内蔵 AI に依頼する

[料金と送信内容](#内蔵aiの利用料金とデータの取り扱い)を確認し、「設定」で OpenAI API キーを登録します。同じ演出を依頼するには、「AIチャット」に次の文を入力し、Ctrl+Enter で送ります。

> title.pngを表示して、intro.mp3を再生して。「設定画面を開きます」と字幕を出して、音声が終わったらsettings.pngに切り替えて2秒間表示して。

「スクリプトを更新しました」と表示されたら、「再生」で仕上がりを確認します。

#### Claude Code や Codex で編集する

新しいプロジェクトには両ツール向けの Broadcascript スキルが入っています。Broadcascript に API キーを登録せずに、スクリプトの作成や修正を依頼できます。

1. [基本操作](#基本操作)で画像を 1 枚追加したプロジェクトを開きます。
2. ドック上部のプロジェクト名をクリックし、「プロジェクトフォルダーを開く」を選びます。
3. Claude Code または Codex でそのフォルダーを開き、次のように依頼します。

   > Broadcascript のスキルを使って、`scene.json` と `main.js` を読んでください。追加した画像を 1.5 秒かけてフェードインさせてください。開始と同時にゆっくり左へ動かし、最後まで一定の速さで移動させてください。全体を 5 秒にして、`main.js` だけを更新してください。

4. OBS の「スクリプト」タブで変更を確認し、「再生」を押します。動きを調整したいときは、同じツールに「移動距離を半分にして」と続けて依頼できます。

`scene.json` は Broadcascript が書き出す素材と選択済み OBS ソースの一覧です。スクリプトで使うファイル名やソースの識別キーを調べるときに参照します。外部ツールがプロジェクトの内容を送信する場合があります。利用前に各ツールの利用条件とデータ送信の設定を確認してください。

### 配信中の演出と録画

配信前に「再生」で画面の切り替わりと音量を確認してください。配信中に「再生」を押すと、視聴者にも映像と音声が届きます。例えば、終わりの挨拶に合わせてロゴを動かすには「ループ再生」をオンにし、挨拶が済んだら「停止」を押します。配信中の録画は OBS 本体で操作します。

普段は演出が終わると元のシーンと配置に戻ります。配信の最後にエンディング画面を残すには、「再生終了・停止時の画面を維持する」をオンにしてください。「元のシーンと配置に戻す」でいつでも戻せます。戻し忘れても、配信と録画が両方止まると自動で戻ります。

配信していないときに OBS 本体で録画を始めると、プレビューが止まります。演出を 1 回分だけ収録するには、「ループ再生」とスタジオモードをオフにし、ほかの出力を止めてから Broadcascript の「録画」を押します。保存先と形式を確認し、「録画開始」を押すとスクリプトの先頭から収録します。最後の演出が終わると録画が止まります。

OBS の現在のキャンバス、トランジション、録画プロファイル、音声トラックを使います。マイクやデスクトップ音声も録画に入る場合があります。収録前に録音トラックを確認してください。共有ソースの音量やテキストを変更すると、ほかのシーンにも反映されます。動画制作には専用のシーンコレクションをおすすめします。

Broadcascript は一時的に素材を追加し、既存のソースの配置を変更します。再生中に対象を編集しないでください。異常終了すると配置を復元できない場合があります。リアルタイム録画ではフレームが欠落する場合があります。

### 内蔵AIの利用料金とデータの取り扱い

内蔵 AI の回答言語には操作画面と同じ言語を指定します。内蔵 AI の利用には、ご自身の OpenAI API キーと利用料金が必要です。同意後、依頼時に会話、スクリプト、プロジェクト内のテキスト・画像・動画の静止画、素材の情報、選択したOBSソースの情報をOpenAIに送ります。スクリプトの編集、再生、録画はオフラインで行えます。

この PC の OBS 設定フォルダーに、Windows DPAPI で暗号化した API キーとプロジェクトごとの下書きを保存します。プロジェクトを開き直すと入力欄に下書きが戻ります。自動送信はありません。

プロジェクトファイルにはソース名、識別子、配置、素材の相対パスや再生時間が含まれます。外部 AI ツールが設定に応じて内容を送信する場合があります。信頼できる素材を使い、生成されたスクリプトを確認してください。

スクリプトを Windows の AppContainer `Broadcascript.Script` 内の独立した QuickJS プロセスで実行します。Node.js、ネットワーク、ファイルシステムは利用できません。スクリプトや実行結果を渡すメッセージの上限は 2 MiB です。実行時間を 3 秒、JavaScript のヒープを 64 MiB に制限します。素材を読み込む処理はホスト側で行います。長い動画や大量の画像を準備するときに多くのメモリを消費する場合があります。

#### 紹介動画の制作時間と利用料金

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

### ビルド

Visual Studio 2022 x64、最近の Windows SDK、CMake 3.28 以降を使用します。

```powershell
cmake -S . -B build_x64 -G "Visual Studio 17 2022" -A x64
cmake --build build_x64 --config Release
ctest --test-dir build_x64 -C Release --output-on-failure
cmake --install build_x64 --config Release --prefix build_x64/package
```

### ライセンス

Broadcascript 本体、オリジナルアイコン、作者が収録した 2 本の実演映像 `assets/piano-bar.gif` と `assets/recording.gif` を [GPL-2.0-or-later](LICENSE) で配布します。倉庫くん用の軽量版 `.soko-kun/image.gif` にも同じライセンスを適用します。

ビルド用ファイルは [obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate) を基にしています。スクリプトの実行に使う [QuickJS-NG](https://github.com/quickjs-ng/quickjs) の MIT ライセンスを配布物に同梱しています。プラグインは OBS 提供の Qt と FFmpeg にリンクします。有料機能、必須の外部有料契約、利用制限のある素材は含みません。

### 更新情報

[GitHub でリリース一覧を見る](https://github.com/AllegroMoltoV/broadcascript/releases)

---

<img src="https://raw.githubusercontent.com/AllegroMoltoV/a11v-dev/main/site/assets/logo-on-light.svg#gh-light-mode-only" alt="a11v lab" width="120"><img src="https://raw.githubusercontent.com/AllegroMoltoV/a11v-dev/main/site/assets/logo-on-dark.svg#gh-dark-mode-only" alt="a11v lab" width="120">

by [a11v lab](https://a11v.dev/broadcascript).

a11v lab のロゴは、このリポジトリのライセンスの対象外です。 / The a11v lab logo is not covered by this repository's license.
