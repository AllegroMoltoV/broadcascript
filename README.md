# Broadcascript

Broadcascript は、OBS Studio を映像制作のためのスクリプトエンジンに変える無料のプラグインです。

ゲームのカットシーンを作るように、ソースの動きやシーンの切り替え、音声や字幕のタイミングを JavaScript で記述できます。OBS がリアルタイムに映像を生成するため、動画制作にもライブ配信にも活用できます。

[ダウンロード](https://github.com/AllegroMoltoV/broadcascript/releases/latest) · [English](#english)

Windows x64 版の OBS Studio 33 以降に対応しています。OBS の表示言語が日本語なら、操作画面とヘルプも日本語で表示します。それ以外の言語では英語で表示します。

「ピアノBar♪もると」の配信中に、話しながら 7 秒間だけ宇宙に飛び出す演出を試しました。背後に地球が現れ、手前で計器が動く間も、アバターの表情はリアルタイムで変わります。演出が終わると、自動で元の状態に戻ります。

![ピアノBar♪もるとの配信で、アバターの背景がバーから宇宙に切り替わり、元に戻る様子](assets/piano-bar.gif)

右の Broadcascript で「再生」を押すと、左の OBS で演出が始まります。※配信に少しラグがあるため、GIF では同じ映像が数秒遅れて届いています。

## できること

- 配信中のシーンで立ち絵や背景を動かす
- 曲のサビに合わせて画像を切り替え、効果音を鳴らす
- 録音したセリフを再生し、その間だけ字幕を表示する
- 挨拶が終わるまでロゴのアニメーションを繰り返し、最後の画面を残す

内蔵の「AIチャット」に作りたい演出を伝えて、スクリプトの作成や修正を依頼することもできます。

## 制作例

[約 30 秒の紹介動画を YouTube で見る](https://youtu.be/sDZvakcQLuI)

この動画も Broadcascript で制作しました。内蔵 AI に画像の動きと字幕の調整を依頼し、OBS でプレビューしながら仕上げました。

また、あれぐろもるとの活動を紹介する 34 秒の予告編も Broadcascript で制作しました。

[あれぐろもるとの予告編を YouTube で見る](https://youtu.be/mbBeUTEdIFE)

この動画では、鍵盤と背景の星を逆方向に動かして奥行きを出しました。ゲームの場面では、心音の間隔を少しずつ縮めて緊張感を出しています。

## インストール

1. OBSを終了し、[最新版](https://github.com/AllegroMoltoV/broadcascript/releases/latest)の `broadcascript-windows-x64.zip` をダウンロードします。
2. ZIP内の `broadcascript` フォルダーを丸ごと `%ProgramData%\obs-studio\plugins` に展開します。ポータブル版の展開先はOBS直下の `plugins` です。
3. OBSを起動し、「ドック」から「Broadcascript」を開きます。

## 基本操作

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

## スクリプトの作成方法

### 自分で書く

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

画像の移動やフェード、BGMのループ再生などの例は、ドックの「?」から開ける[操作方法とコマンド一覧](docs/help.md)にあります。

### 内蔵 AI に依頼する

[料金と送信内容](#内蔵aiの利用料金とデータの取り扱い)を確認し、「設定」で OpenAI API キーを登録します。同じ演出を依頼するには、「AIチャット」に次の文を入力し、Ctrl+Enter で送ります。

> title.pngを表示して、intro.mp3を再生して。「設定画面を開きます」と字幕を出して、音声が終わったらsettings.pngに切り替えて2秒間表示して。

「スクリプトを更新しました」と表示されたら、「再生」で仕上がりを確認します。

### Claude Code や Codex で編集する

新しいプロジェクトには両ツール向けの Broadcascript スキルが入っています。Broadcascript に API キーを登録せずに、スクリプトの作成や修正を依頼できます。

1. [基本操作](#基本操作)で画像を 1 枚追加したプロジェクトを開きます。
2. ドック上部のプロジェクト名をクリックし、「プロジェクトフォルダーを開く」を選びます。
3. Claude Code または Codex でそのフォルダーを開き、次のように依頼します。

   > Broadcascript のスキルを使って、`scene.json` と `main.js` を読んでください。追加した画像を 1.5 秒かけてフェードインさせてください。開始と同時にゆっくり左へ動かし、最後まで一定の速さで移動させてください。全体を 5 秒にして、`main.js` だけを更新してください。

4. OBS の「スクリプト」タブで変更を確認し、「再生」を押します。動きを調整したいときは、同じツールに「移動距離を半分にして」と続けて依頼できます。

`scene.json` は Broadcascript が書き出す素材と選択済み OBS ソースの一覧です。スクリプトで使うファイル名やソースの識別キーを調べるときに参照します。外部ツールがプロジェクトの内容を送信する場合があります。利用前に各ツールの利用条件とデータ送信の設定を確認してください。

## 配信中の演出と録画

配信前に「再生」で画面の切り替わりと音量を確認してください。配信中に「再生」を押すと、視聴者にも映像と音声が届きます。例えば、終わりの挨拶に合わせてロゴを動かすには「ループ再生」をオンにし、挨拶が済んだら「停止」を押します。配信中の録画は OBS 本体で操作します。

普段は演出が終わると元のシーンと配置に戻ります。配信の最後にエンディング画面を残すには、「再生終了・停止時の画面を維持する」をオンにしてください。「元のシーンと配置に戻す」でいつでも戻せます。戻し忘れても、配信と録画が両方止まると自動で戻ります。

配信していないときに OBS 本体で録画を始めると、プレビューが止まります。演出を 1 回分だけ収録するには、「ループ再生」をオフにして Broadcascript の「録画」を押します。保存先と形式を確認し、「録画開始」を押すとスクリプトの先頭から収録します。最後の演出が終わると録画が止まります。

マイクやデスクトップ音声も録画に入る場合があります。収録前に録音トラックを確認してください。共有ソースの音量やテキストを変更すると、ほかのシーンにも反映されます。動画制作には専用のシーンコレクションをおすすめします。

## 内蔵AIの利用料金とデータの取り扱い

内蔵 AI の回答言語には操作画面と同じ言語を指定します。内蔵 AI の利用には、ご自身の OpenAI API キーと利用料金が必要です。同意後、依頼時に会話、スクリプト、プロジェクト内のテキスト・画像・動画の静止画、素材の情報、選択したOBSソースの情報をOpenAIに送ります。スクリプトの編集、再生、録画はオフラインで行えます。

入力中の依頼文をプロジェクトごとに暗号化し、このPCのOBS設定フォルダーに保存します。再び開くと入力欄に戻ります。自動送信はありません。

### 紹介動画の制作時間と利用料金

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

## English

Broadcascript is a free plugin that turns OBS Studio into a scriptable, real-time video engine.

Much like scripting a cutscene in a game, you can choreograph source animations, scene changes, audio, and captions with JavaScript. OBS renders everything in real time, whether you're producing a video or streaming live.

[Download for Windows x64](https://github.com/AllegroMoltoV/broadcascript/releases/latest) · [日本語](#broadcascript)

Requires OBS Studio 33 or later on Windows x64. The dock and [help](docs/help.en.md) use Japanese when OBS is set to Japanese and English otherwise. AI Chat requests replies in the same language as the dock.

During a Piano Bar Molto livestream, the host took a seven-second trip into orbit without pausing the conversation. As Earth appears in the background and the instruments move in the foreground, the avatar’s expression continues to change in real time. When the sequence ends, Broadcascript automatically restores the original scene and layout.

![The live avatar at Piano Bar Molto as the bar gives way to a view of Earth and then returns](assets/piano-bar.gif)

Clicking Play in Broadcascript on the right starts the sequence in OBS on the left. In the GIF, you can see the same sequence appear a few seconds later in the stream preview because of the broadcast delay.

### What you can do

- Move avatars and backgrounds in your live scene.
- Switch images and play sound effects on a musical cue.
- Show captions for the duration of a recorded line.
- Loop a logo animation through your closing remarks and hold the final frame.

You can also describe the effect you want and ask the built-in AI Chat to write or revise the script.

### Made with Broadcascript

[Watch the 30-second introduction on YouTube](https://youtu.be/sDZvakcQLuI)

The creator used Broadcascript to make this video, previewing each change in OBS and asking AI Chat to adjust image movement and captions.

The creator also used Broadcascript to make a 34-second trailer showcasing Allegro Molto’s work.

[Watch the Allegro Molto trailer on YouTube](https://youtu.be/mbBeUTEdIFE)

In the trailer, the piano keys and the stars behind them move in opposite directions to create a sense of depth. During a game sequence, a heartbeat gradually speeds up to build tension.

### Installation

Before extracting the ZIP, verify its build provenance with GitHub CLI using `gh attestation verify broadcascript-windows-x64.zip --repo AllegroMoltoV/broadcascript --signer-workflow AllegroMoltoV/broadcascript/.github/workflows/windows.yml`. Check that the reported tag matches the release you chose.

Close OBS. Extract the Windows release ZIP under `%ProgramData%\obs-studio\plugins` or under `plugins` in a portable OBS installation. Keep the directory structure, including the isolated worker. The main module is `broadcascript/broadcascript.dll`. Restart OBS and open Docks → Broadcascript.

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

To play the first three seconds of a project video, add `clip.mp4` and use this script.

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

Use `audio("audio/music.wav").play()` for music or sound effects. Use `say()` to play an existing recording and display the supplied text as a caption. Broadcascript does not generate speech from text.

See the [scripting reference](skills/broadcascript/SKILL.md). The dock evaluates the script before playback. Animations and `play()` leave the timeline cursor in place. Each `say()` advances it by the clip length. Playback runs until the last finite action ends. Looping music does not extend the timeline. Click the question mark in the dock for [offline help](docs/help.en.md).

#### Ask AI Chat

Review [costs and data handling](#ai-chat-costs-and-data-handling), then enter your OpenAI API key in Settings. To try the same example, send this request in AI Chat with Ctrl+Enter.

> Show title.png and play intro.mp3 with the caption “Let’s open Settings.” When the audio ends, switch to settings.png for two seconds.

Once the script is updated, click Play to preview it.

#### Edit with Claude Code or Codex

New projects include a Broadcascript skill for both tools. You can leave the API key in Broadcascript unset.

1. Open the project with one image from [Getting started](#getting-started).
2. Click the project name at the top of the dock and choose Open project folder.
3. Open that folder in Claude Code or Codex and try this request.

   > Use the Broadcascript skill. Read `scene.json` and `main.js`. Fade the image in over 1.5 seconds. Start moving it slowly to the left immediately and keep it moving at a constant speed for the full five seconds. Edit only `main.js`.

4. Review the changes in the Script tab and click Play. To refine the shot, ask the same tool to halve the distance the image travels.

Broadcascript writes the asset list and selected OBS item keys to `scene.json`. Use it as a reference when editing `main.js`. External tools have their own terms and data settings.

### Live playback and recording

When you click Play while live, viewers see and hear the performance. Enable Loop to animate your logo throughout your closing remarks, then click Stop. OBS keeps streaming and recording. Use the OBS Controls dock to manage recordings while live.

By default, the original scene and layout return when the script stops. To leave your closing screen visible, enable Keep screen on finish or stop. Click Restore scene and layout to return at any time. If you leave it up while live, Broadcascript restores the layout once streaming and recording have both stopped.

Starting a recording in OBS during an offline preview stops the script. To record one pass with Broadcascript, turn off Loop and Studio Mode and stop other outputs. Use a dedicated scene collection. Check recording tracks, microphone, desktop audio and monitoring before recording. OBS may capture other active sources. The dock uses the current canvas, transition and recording profile. It temporarily adds media and can change existing scene items, including shared text. Do not edit those items during playback. An interrupted process cannot guarantee restoration. Real-time recording can drop frames.

### AI Chat costs and data handling

Optional AI chat sends your request, conversation, script, project text, images, video stills, file metadata and selected OBS item information to OpenAI after consent. It uses your own API key. OpenAI API charges apply. Editing, playback and recording work offline.

Windows DPAPI protects the API key and unsent drafts in the local OBS settings folder. Each project has its own draft. Reopening the project restores it without sending it.

Project files include source names, IDs, transforms, relative media names and durations. External AI clients follow their own data settings and may transmit project content. Use trusted local media and review generated scripts. Scripts run in a QuickJS worker under a Windows AppContainer named Broadcascript.Script. No Node.js, network or filesystem APIs are provided to scripts. Source files and output share a 2 MiB message limit. The worker has a three-second timeout and a 64 MiB JavaScript heap. Media is decoded by the host. Long clips and large image sets can consume substantial memory during preparation.

#### Time and cost of making the introduction

On December 14, 2026, the developer made two versions of the 30-second demo. Requests included adding a translucent black background with rounded corners to captions and holding a close-up of the relevant area in shots 2 and 3.

| Metric | First attempt | Second attempt |
| --- | ---: | ---: |
| Elapsed time | About 29 minutes | About 23 minutes |
| OpenAI API requests | 16 | 8 |
| Estimated OpenAI API cost | $0.13 | $0.08 |

Elapsed time runs from the first AI request to the end of recording. It excludes advance asset preparation and the later recording with background music for YouTube.

Estimates use GPT-6.1 Terra usage during each session and [OpenAI’s published rates](https://developers.openai.com/api/docs/pricing). They exclude other services such as voice generation. Costs vary with the assets, prompts, and number of revisions, even for videos of the same length.

## Build and license

Use Visual Studio 2022 x64, a recent Windows SDK and CMake 3.28 or later.

```powershell
cmake -S . -B build_x64 -G "Visual Studio 17 2022" -A x64
cmake --build build_x64 --config Release
ctest --test-dir build_x64 -C Release --output-on-failure
cmake --install build_x64 --config Release --prefix build_x64/package
```

Broadcascript, the original icon and the creator’s two recorded demonstrations (`assets/piano-bar.gif` and `assets/recording.gif`) are distributed under [GPL-2.0-or-later](LICENSE). The smaller copy of the livestream demo in `.soko-kun/image.gif` uses the same license.

Build files are adapted from [obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate). The worker includes [QuickJS-NG](https://github.com/quickjs-ng/quickjs) under the MIT license, included in the package. The plugin links to OBS, Qt and FFmpeg supplied with OBS. No paid features, mandatory external subscriptions or restricted media are bundled.

[Release notes / 更新履歴](https://github.com/AllegroMoltoV/broadcascript/releases)
