#pragma once
#include <QtCore/QtCore>
#include <QImageReader>
#include <stdexcept>
#include "sandbox.h"
extern "C" {
#include <libavformat/avformat.h>
}

namespace bc {
inline constexpr char noScriptActions[] = "スクリプトに有効な操作がありません";
inline constexpr char invalidScriptDuration[] = "スクリプトの再生時間を確認してください";

inline void require(bool ok, const QString &why)
{
	if (!ok)
		throw std::runtime_error(why.toStdString());
}
inline QByteArray readFile(QString path)
{
	QFile f(path);
	require(f.open(QIODevice::ReadOnly) && f.size() < qint64(capacity), path + " を読み込めません");
	return f.readAll();
}
inline void saveFile(QString path, QByteArray bytes)
{
	QSaveFile f(path);
	require(f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size() && f.commit(),
		path + " を保存できません");
}
inline double audioSeconds(QString path)
{
	AVFormatContext *ctx = nullptr;
	const AVInputFormat *format = av_find_input_format(path.endsWith(".wav", Qt::CaseInsensitive) ? "wav" : "mp3");
	require(format && avformat_open_input(&ctx, path.toUtf8(), format, nullptr) == 0, "音声を開けません " + path);
	const bool ok = avformat_find_stream_info(ctx, nullptr) >= 0 &&
			av_find_best_stream(ctx, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0) >= 0;
	const double duration = double(ctx->duration) / AV_TIME_BASE;
	avformat_close_input(&ctx);
	require(ok && duration > 0, "音声長を取得できません " + path);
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
		require(!base.isEmpty() && !base.startsWith("//"), "ローカルの作品フォルダーを選択してください");
		for (QString sub : {"images", "audio"}) {
			QDir dir(base + "/" + sub);
			require(dir.canonicalPath() == dir.absolutePath(), "作品内の通常フォルダーが必要です " + sub);
			for (auto &file : dir.entryInfoList(QDir::Files)) {
				auto key = sub + "/" + file.fileName();
				auto ext = file.suffix().toLower();
				bool sound = sub == "audio";
				if (!(sound ? QStringList{"wav", "mp3"} : QStringList{"jpg", "jpeg", "png"})
					     .contains(ext))
					continue;
				require(!file.isSymLink() && !file.isJunction() &&
						file.canonicalFilePath() == file.absoluteFilePath(),
					"リンク参照不可 " + key);
				QString path = file.absoluteFilePath();
				if (freeze) {
					auto copy = cache.filePath(QString::number(files.size()) + "." + ext);
					require(cache.isValid() && QFile::copy(path, copy),
						"素材を固定できません " + key);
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
						"画像を読み込めません " + key);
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
		require(style.isNull() || (style.isObject() && captionKey.isEmpty()),
			"captionStyleは標準字幕で使用してください。captionsとの併用はできません。");
		auto seq = out["events"].toArray();
		end = out["end"].toDouble(-1);
		require(end >= 0 && !seq.empty(), noScriptActions);
		for (const auto &v : seq) {
			auto o = v.toObject();
			auto num = [&](QString name) {
				require(o[name].isDouble(), "数値が必要です " + name);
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
			require(QStringList{"move", "scale", "rotate", "hide", "show", "text", "play", "stop", "volume",
					    "scene", "say"}
						.contains(a.op) &&
					!a.key.isEmpty() && !a.key.contains(QChar::Null) && a.t >= 0 && a.dt >= 0 &&
					a.t + a.dt <= double(INT_MAX) / 1000 && std::abs(a.x) <= INT_MAX &&
					std::abs(a.y) <= INT_MAX &&
					QStringList{"linear", "easeIn", "easeOut", "smooth"}.contains(a.ease),
				"無効な操作 " + a.op + " " + a.key);
			if (a.op == "say")
				require(a.x >= 0 && a.y >= 0 && a.x + a.y < a.dt && !a.text.isEmpty() &&
						media.lengths.value(a.key).toDouble() == a.dt,
					"字幕と音声を確認してください " + a.key);
			if (a.op == "volume")
				require(a.x >= 0 && a.x <= 1, "音量は0〜1です");
			if (a.op == "scale")
				require(a.x > 0, "倍率は正の数です");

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
			require(until.value(key) <= e.t, "操作時間が重複しています " + e.key + " " + e.op);
			until[key] = e.t + e.dt;
		}
		for (double t : tails)
			end = std::max(end, t);
		require(end > 0 && end <= double(INT_MAX) / 1000, invalidScriptDuration);
	}
};
} // namespace bc
