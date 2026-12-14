# Broadcascriptの設計

スクリプトで映像と音声を制御し、OBSで再生・録画するための設計です。試用版の使い方は[プロジェクトのREADME](../README.md)にあります。

| 読みたい内容 | 文書 |
| --- | --- |
| 素材の準備から録画までの流れ | [利用シナリオ](explanation/user-scenarios.md) |
| ドックのタブと素材の追加方法 | [画面仕様](reference/ui.md) |
| スクリプトと原稿の違い | [用語集](term.md) |
| 利用者ができることと合格条件 | [要件](requirements.md) |
| AI、スクリプト、OBSの役割分担 | [設計](explanation/design.md) |
| OBS内でAIに依頼できるようにする理由 | [決定記録001](decision/001-integrated-ai.md) |
| スクリプトの編集場所とAIの変更を反映する条件 | [決定記録002](decision/002-script-editing.md) |
| 作品の種類に共通する制作の流れ | [決定記録003](decision/003-script-driven-production.md) |
| スクリプトの生成・修正と画像の理解に使うモデル | [決定記録004](decision/004-ai-model.md) |
| 内蔵AIが参照できる素材とOBSの情報 | [決定記録005](decision/005-ai-inputs.md) |
| OpenAI APIキーの保存と削除 | [決定記録006](decision/006-api-key.md) |
| OBSソースの共有と録画結果の扱い | [決定記録007](decision/007-obs-behavior.md) |

作品例は共通の操作で作れる演出を示しています。
