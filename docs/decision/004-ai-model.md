# 004 初版のスクリプト生成と画像理解にGPT-6.1 Terraを使う

2026年12月13日採用

## 決定

内蔵AIによるスクリプトの生成・修正と画像の理解に、OpenAIのResponses APIを使う。`model`を`gpt-6.1-terra`、`reasoning.effort`を`low`に固定する。初版にモデル選択画面を設けない。

## 理由

Broadcascriptで使える命令と時間の進み方をAIに伝え、生成したスクリプトを再生前にプラグインで検証できる。[GPT-6.1 Terra](https://developers.openai.com/api/docs/models/gpt-6.1-terra)は画像入力に対応し、AI Assistant for OBSでも同じモデルと推論強度を使っている。初版の設定を一つに絞ると、利用者がモデルを選ぶ手間を省ける。

## 判断を見直す条件

Broadcascriptでの生成品質は未検証。[4種類の作品例](../explanation/user-scenarios.md)でスクリプトの新規生成と部分修正を試す。再生前の検証に加え、映像と音声で演出のタイミングや修正対象外の演出の維持を確認する。例えば字幕だけを直す依頼でBGMの開始位置が変われば、スクリプトが実行できても修正に失敗している。

モデルに起因する問題が疑われる場合、同じ素材と指示でGPT-6.2 Solと比較する。自動で別のモデルに切り替えない。

内蔵AIが参照できる情報を[決定記録005](005-ai-inputs.md)に示す。
