# Broadcascriptのドキュメント

[導入方法](../README.md)と[OBS同梱ヘルプ](help.md)を公開版の利用者向けに用意しています。

## 動画を作る

| 目的 | 参照先 |
| --- | --- |
| 初めて画像を動かして録画する | [はじめに・基本操作](help.md#はじめに基本操作) |
| ファイルや既存のOBSソースを追加する | [プロジェクト・素材の管理](help.md#プロジェクト素材の管理) |
| AIに演出の作成や修正を依頼する | [AIチャット](help.md#aiチャット) |
| スクリプトを編集する | [スクリプト](help.md#スクリプト) |
| 命令の引数や使用例を調べる | [コマンド一覧](help.md#コマンド一覧) |
| 収録結果を確認する | [再生と録画](help.md#再生と録画) |
| エラーに対処する | [よくある質問・トラブル対応](help.md#よくある質問トラブル対応) |

## 仕様と設計を調べる

| 目的 | 参照先 |
| --- | --- |
| 日本語と英語の用語を照合する | [用語集](term.md) |
| ファイルとOBSソースの違い、字幕の表示先、再生後の復元範囲を調べる | [素材とOBSソースの仕様](reference/assets.md) |
| ドックのボタンや画面の状態を確認する | [画面仕様](reference/ui.md) |
| 利用者ができることと合格条件を確認する | [要件](requirements.md) |
| 作品による演出の違いを理解する | [利用シナリオ](explanation/user-scenarios.md) |
| スクリプト、内蔵AI、OBSの役割分担を理解する | [全体設計](explanation/design.md) |

## 設計上の決定と理由

| 内容 | 参照先 |
| --- | --- |
| OBS内でAIに依頼できるようにする理由 | [決定記録001](decision/001-integrated-ai.md) |
| スクリプトの編集場所とAIの変更を反映する条件 | [決定記録002](decision/002-script-editing.md) |
| 作品の種類に共通する制作の流れ | [決定記録003](decision/003-script-driven-production.md) |
| スクリプトの生成・修正と画像の理解に使うモデル | [決定記録004](decision/004-ai-model.md) |
| 内蔵AIが参照できる素材とOBSの情報 | [決定記録005](decision/005-ai-inputs.md) |
| OpenAI APIキーの保存と削除 | [決定記録006](decision/006-api-key.md) |
| OBSソースの共有と録画結果の扱い | [決定記録007](decision/007-obs-behavior.md) |
