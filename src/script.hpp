#pragma once
#include <QtCore/QtCore>
#include <QImageReader>
#include <stdexcept>
#include "sandbox.h"
extern "C" {
#include <libavformat/avformat.h>
}

namespace bc {
inline constexpr char noScriptActions[] =
	"スクリプトに有効な操作がありません。画像の表示や音声の再生を追加してください。";
inline constexpr char invalidScriptDuration[] =
	"再生時間が範囲外です。wait(1)などで時間を進め、長すぎる待ち時間を短くしてください。";

inline void require(bool ok, const QString &why)
{
	if (!ok)
		throw std::runtime_error(why.toStdString());
}
inline void requireScript(bool ok, const QString &why)
{
	if (!ok)
		throw ScriptError(why.toStdString());
}
inline QByteArray readFile(QString path)
{
	QFile f(path);
	require(f.open(QIODevice::ReadOnly), path + " を開けません。ファイルの場所と読み取り権限を確認してください。");
	auto bytes = f.read(capacity);
	require(f.error() == QFileDevice::NoError, path + " を読み込めません。ファイルを開き直してください。");
	require(bytes.size() < qsizetype(capacity),
		path + " が読み込み上限に達しました。2 MiB未満のファイルを使用してください。");
	return bytes;
}
inline void saveFile(QString path, QByteArray bytes)
{
	QSaveFile f(path);
	require(f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size() && f.commit(),
		path + " を保存できません。ほかのアプリでファイルを閉じ、書き込み権限と空き容量を確認してください。");
}
inline double audioSeconds(QString path)
{
	AVFormatContext *ctx = nullptr;
	const AVInputFormat *format = av_find_input_format(path.endsWith(".wav", Qt::CaseInsensitive) ? "wav" : "mp3");
	require(format && avformat_open_input(&ctx, path.toUtf8(), format, nullptr) == 0,
		"音声を開けません。再生できるWAVまたはMP3に差し替えてください。対象　" + path);
	const bool ok = avformat_find_stream_info(ctx, nullptr) >= 0 &&
			av_find_best_stream(ctx, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0) >= 0;
	const double duration = double(ctx->duration) / AV_TIME_BASE;
	avformat_close_input(&ctx);
	require(ok && duration > 0, "音声の長さを読み取れません。WAVまたはMP3で保存し直してください。対象　" + path);
	return duration;
}
struct Asset {
	QString path;
	double duration = 0;
};
struct Media {
	QTemporaryDir cache;
	QMap<QString, Asset> files;
	QJsonObject lengths;
	QJsonArray list;
	// Resolve only direct children of the two local media directories.
	void scan(const QString &root, bool freeze)
	{
		const QString base = QDir(root).canonicalPath();
		require(!base.isEmpty() && !base.startsWith("//"),
			"素材を読み込めません。このPCにあるプロジェクトフォルダーを開いてください。");
		for (QString sub : {"images", "audio"}) {
			QDir dir(base + "/" + sub);
			require(dir.canonicalPath() == dir.absolutePath(),
				"素材フォルダーを開けません。リンクを使わずにプロジェクト内に次のフォルダーを作成してください。対象　" +
					sub);
			for (auto &file : dir.entryInfoList(QDir::Files)) {
				auto key = sub + "/" + file.fileName();
				auto ext = file.suffix().toLower();
				bool sound = sub == "audio";
				if (!(sound ? QStringList{"wav", "mp3"} : QStringList{"jpg", "jpeg", "png"})
					     .contains(ext))
					continue;
				require(!file.isSymLink() && !file.isJunction() &&
						file.canonicalFilePath() == file.absoluteFilePath(),
					"リンク先の素材を読み込めません。下記の場所に実ファイルをコピーしてください。対象　" +
						key);
				QString path = file.absoluteFilePath();
				if (freeze) {
					auto copy = cache.filePath(QString::number(files.size()) + "." + ext);
					require(cache.isValid() && QFile::copy(path, copy),
						"再生用に素材をコピーできません。ファイルの読み取り権限と空き容量を確認してください。対象　" +
							key);
					path = copy;
				}
				QJsonObject info{{"path", key}};
				double dt = 0;
				if (sound) {
					dt = audioSeconds(path);
					lengths[key] = dt;
					info["seconds"] = dt;
				} else {
					QImageReader reader(path, ext == "png" ? "png" : "jpeg");
					reader.setAutoDetectImageFormat(false);
					auto size = reader.size();
					require(size.isValid() && (!freeze || !reader.read().isNull()),
						"画像を読み込めません。PNGまたはJPEGで保存し直してください。対象　" +
							key);
					info["width"] = size.width();
					info["height"] = size.height();
				}
				list.append(info);
				files[key] = {path, dt};
			}
		}
	}
};
struct Event {
	QString op, key, ease, text;
	double t, dt, x, y;
	bool started = false, done = false;
	float startX = 0, startY = 0;
};
struct Timeline {
	std::vector<Event> events;
	double end = 0;
	QString captionKey;
	QJsonValue style;
	void compile(QString exe, QByteArray library, QByteArray script, const Media &media)
	{
		QByteArray program =
			"(()=>{'use strict';const lengths=" +
			QJsonDocument(media.lengths).toJson(QJsonDocument::Compact) + ";\n" + library +
			"\nFunction('source','image','audio','say','wait','at','parallel','scene','captions','captionStyle'," +
			QJsonDocument(QJsonArray{QString::fromUtf8(script)}).toJson(QJsonDocument::Compact) +
			"[0])(source,image,audio,say,wait,at,parallel,scene,captions,captionStyle);\nreturn JSON.stringify({events,captionKey,style,end:Math.max(cursor,end)});})()";
		auto raw = evaluate(QDir::toNativeSeparators(exe).toStdWString(), program.toStdString());
		auto out = QJsonDocument::fromJson(QByteArray::fromStdString(raw)).object();
		captionKey = out["captionKey"].toString();
		style = out["style"];
		requireScript(style.isNull() || (style.isObject() && captionKey.isEmpty()),
			      "captionStyleは標準字幕で使用してください。captionsとの併用はできません。");
		auto seq = out["events"].toArray();
		end = out["end"].toDouble(-1);
		requireScript(end >= 0 && !seq.empty(), noScriptActions);
		for (const auto &v : seq) {
			auto o = v.toObject();
			auto num = [&](QString name) {
				requireScript(o[name].isDouble(),
					      "数値以外の値が渡されました。次の引数を数値で指定してください。対象　" +
						      name);
				return o[name].toDouble();
			};
			Event a{o["op"].toString(),
				o["target"].toString(),
				o["ease"].toString(),
				o["text"].toString(),
				num("t"),
				num("dt"),
				num("x"),
				num("y")};
			requireScript(
				QStringList{"move", "scale", "rotate", "hide", "show", "text", "play", "stop", "volume",
					    "scene", "say"}
						.contains(a.op) &&
					!a.key.isEmpty() && !a.key.contains(QChar::Null) && a.t >= 0 && a.dt >= 0 &&
					a.t + a.dt <= double(INT_MAX) / 1000 && std::abs(a.x) <= INT_MAX &&
					std::abs(a.y) <= INT_MAX &&
					QStringList{"linear", "easeIn", "easeOut", "smooth"}.contains(a.ease),
				"操作名または引数が無効です。ヘルプの「コマンド一覧」で書き方を確認してください。対象　" +
					a.op + " " + a.key);
			if (a.op == "say") {
				require(media.lengths.contains(a.key),
					"字幕に使う音声が見つかりません。「素材」の音声ファイル名とsayのパスを合わせてください。\n対象　" +
						a.key);
				requireScript(
					a.x >= 0 && a.y >= 0 && a.x + a.y < a.dt && !a.text.isEmpty() &&
						media.lengths.value(a.key).toDouble() == a.dt,
					"字幕の内容または表示時間が無効です。sayに字幕を入力し、delayとtrimの合計を音声より短くしてください。対象　" +
						a.key);
			}
			if (a.op == "volume")
				requireScript(a.x >= 0 && a.x <= 1,
					      "音量が範囲外です。volumeに0〜1の値を指定してください。");
			if (a.op == "scale")
				requireScript(a.x > 0, "倍率が範囲外です。scaleToに0より大きな値を指定してください。");

			end = std::max(end, a.t + a.dt);
			events.push_back(a);
		}
		std::stable_sort(events.begin(), events.end(), [](auto &a, auto &b) { return a.t < b.t; });
		QMap<QString, double> tails;
		QMap<QPair<QString, QString>, double> until;
		for (auto &e : events) {
			if (e.op == "play" && !e.x && media.lengths.contains(e.key))
				tails[e.key] = e.t + media.lengths[e.key].toDouble();
			else if (e.op == "stop" || e.op == "say" || e.op == "play")
				tails.remove(e.key);
			QString prop = e.op == "hide" ? "show" : e.op;
			auto key = qMakePair(prop, e.op == "say" || e.op == "scene" ? QString() : e.key);
			requireScript(until.value(key) <= e.t,
				      "操作時間が重複しています。開始時刻または長さを調整してください。\n対象　" +
					      e.key + " " + e.op);
			until[key] = e.t + e.dt;
		}
		for (double t : tails)
			end = std::max(end, t);
		requireScript(end > 0 && end <= double(INT_MAX) / 1000, invalidScriptDuration);
	}
};
} // namespace bc
