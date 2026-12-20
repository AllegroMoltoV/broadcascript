#pragma once
#include "player.hpp"
#include <QtWidgets/QtWidgets>
extern "C" {
#include <libswscale/swscale.h>
}
namespace bc {
inline QString localFile(const QString &root, const QString &relative)
{
	auto path = QDir(root).absoluteFilePath(relative);
	QFileInfo info(path);
	require(info.isFile() && !info.isSymLink() && !info.isJunction() && info.canonicalFilePath() == path,
		loc("通常のファイルを確認できません。プロジェクト内に実ファイルを置いてください。対象　",
		    "Use a regular file inside the project.\n") +
			relative);
	return path;
}
inline QString category(QString ext)
{
	ext = ext.toLower();
	if (QStringList{"png", "jpg", "jpeg"}.contains(ext))
		return "images";
	if (QStringList{"wav", "mp3"}.contains(ext))
		return "audio";
	if (QStringList{"txt", "md"}.contains(ext))
		return "texts";
	if (QStringList{"mp4", "mkv", "mov"}.contains(ext))
		return "videos";
	return {};
}
inline QJsonObject videoInfo(const QString &path, QImage *image, const QString &key = {})
{
	Resource<AVFormatContext, avformat_close_input> f;
	auto err = loc("動画を読み込めません。再生できる動画をMP4、MOV、MKVのいずれかで追加し直してください。対象　",
		       "Cannot read this video. Add a playable MP4, MOV or MKV file.\n") +
		   (key.isEmpty() ? QFileInfo(path).fileName() : key);
	auto fmt = av_find_input_format(path.endsWith(".mkv", Qt::CaseInsensitive) ? "matroska" : "mov");
	require(fmt && avformat_open_input(&f.p, path.toUtf8(), fmt, nullptr) == 0 &&
			avformat_find_stream_info(f.p, nullptr) >= 0,
		err);
	const AVCodec *codec = nullptr;
	int id = av_find_best_stream(f.p, AVMEDIA_TYPE_VIDEO, -1, -1, &codec, 0);
	require(id >= 0 && codec, err);
	auto par = f.p->streams[id]->codecpar;
	QJsonObject meta{{"width", par->width},
			 {"height", par->height},
			 {"seconds", double(f.p->duration) / AV_TIME_BASE}};
	if (!image)
		return meta;
	Resource<AVCodecContext, avcodec_free_context> ctx{avcodec_alloc_context3(codec)};
	Resource<AVFrame, av_frame_free> frame{av_frame_alloc()};
	Resource<AVPacket, av_packet_free> packet{av_packet_alloc()};
	require(ctx.p && frame.p && packet.p && avcodec_parameters_to_context(ctx.p, par) == 0 &&
			avcodec_open2(ctx.p, codec, nullptr) == 0,
		err);
	while (true) {
		bool eof = av_read_frame(f.p, packet.p) < 0;
		if (eof || packet.p->stream_index == id) {
			int sent = avcodec_send_packet(ctx.p, eof ? nullptr : packet.p);
			require(sent >= 0, err);
			int got = avcodec_receive_frame(ctx.p, frame.p);
			if (!got)
				break;
			require(!eof && got == AVERROR(EAGAIN), err);
		}
		av_packet_unref(packet.p);
	}
	auto v = frame.p;
	QSize size(v->width, v->height);
	if (size.width() > 1024 || size.height() > 1024)
		size.scale(1024, 1024, Qt::KeepAspectRatio);
	*image = QImage(size, QImage::Format_RGB888);
	require(!image->isNull(), err);
	auto scaler = sws_getContext(v->width, v->height, AVPixelFormat(v->format), size.width(), size.height(),
				     AV_PIX_FMT_RGB24, SWS_BILINEAR, nullptr, nullptr, nullptr);
	require(scaler, err);
	uint8_t *dst[] = {image->bits(), nullptr, nullptr, nullptr};
	int stride[] = {int(image->bytesPerLine()), 0, 0, 0};
	auto rows = sws_scale(scaler, v->data, v->linesize, 0, v->height, dst, stride);
	sws_freeContext(scaler);
	require(rows == size.height(), err);
	return meta;
}
inline void prepareVideos(Media &media, const QString &root, const Timeline &timeline)
{
	QSet<QString> wanted;
	for (const auto &e : timeline.events)
		if (e.op != "scene" && e.key.startsWith("videos/"))
			wanted.insert(e.key);
	if (wanted.isEmpty())
		return;

	// Match real directory entries before using a script key as a path.
	const auto base = QDir(root).canonicalPath();
	QDir dir(base + "/videos");
	const QFileInfo folder(dir.absolutePath());
	require(!base.isEmpty() && !base.startsWith("//") && !folder.isSymLink() && !folder.isJunction() &&
			dir.canonicalPath() == dir.absolutePath(),
		loc("動画を開けません。プロジェクト内にリンクを使わずvideosフォルダーを作成してください。",
		    "Create a regular videos folder inside the local project."));
	for (const auto &file : dir.entryInfoList(QDir::Files)) {
		auto key = "videos/" + file.fileName();
		if (file.suffix().compare("mp4", Qt::CaseInsensitive) || !wanted.remove(key))
			continue;
		auto copy = media.snapshot(localFile(base, key), key);
		videoInfo(copy, nullptr, key);
		media.files[key] = {copy};
	}
	require(wanted.isEmpty(),
		loc("動画が見つかりません。videosフォルダーの直下にMP4を置き、ファイル名を合わせてください。対象　",
		    "Video not found. Place the MP4 directly in videos and match its file name.\n") +
			wanted.values().join(", "));
}
inline void references(Media &m, const QString &root)
{
	for (QString sub : {"texts", "videos"}) {
		QDir dir(root + "/" + sub);
		if (!dir.exists())
			continue;
		require(dir.canonicalPath() == dir.absolutePath(),
			loc("リンク先の素材を使えません。プロジェクト内に通常のフォルダーを作成してください。対象　",
			    "Linked folders are not supported. Create a regular folder in the project.\n") +
				sub);
		for (auto &f : dir.entryInfoList(QDir::Files)) {
			if (category(f.suffix()) != sub)
				continue;
			auto key = sub + "/" + f.fileName();
			auto path = localFile(root, key);
			QJsonObject item;
			if (sub == "videos")
				item = videoInfo(path, nullptr);
			item["path"] = key;
			m.list.append(item);
		}
	}
}
class Files : public QListWidget {
public:
	std::function<void(QStringList)> addPaths;
	Files()
	{
		setAcceptDrops(true);
		setDragDropMode(QAbstractItemView::DropOnly);
	}
	void dragEnterEvent(QDragEnterEvent *e) override
	{
		if (e->mimeData()->hasUrls())
			e->acceptProposedAction();
	}
	void dragMoveEvent(QDragMoveEvent *e) override
	{
		if (e->mimeData()->hasUrls())
			e->acceptProposedAction();
	}
	void dropEvent(QDropEvent *e) override
	{
		QStringList paths;
		for (auto url : e->mimeData()->urls())
			if (url.isLocalFile())
				paths << url.toLocalFile();
		if (!paths.isEmpty()) {
			e->setDropAction(Qt::CopyAction);
			e->accept();
			addPaths(paths);
		}
	}
};
inline bool selectItems(QWidget *parent, QSet<QString> &selected)
{
	Inventory full;
	QDialog dialog(parent);
	dialog.setWindowTitle(loc("OBSソースを選択", "Choose OBS sources"));
	auto col = new QVBoxLayout(&dialog);
	auto tree = new QTreeWidget;
	tree->setHeaderLabels({loc("シーン / ソース", "Scene / Source"), loc("共有先", "Also used in")});
	tree->setColumnWidth(0, 245);
	col->addWidget(tree);
	QMap<QString, QStringList> uses;
	QMap<QString, QTreeWidgetItem *> groups;
	for (auto entry : full.list) {
		auto o = entry.toObject();
		uses[o["key"].toString().section(':', -1)] << o["scene"].toString();
	}
	for (auto entry : full.list) {
		auto o = entry.toObject();
		auto scene = o["scene"].toString(), key = o["key"].toString();
		auto &group = groups[scene];
		if (!group)
			group = new QTreeWidgetItem(tree, QStringList{scene});
		auto shared = uses[key.section(':', -1)];
		auto row = new QTreeWidgetItem(
			group, QStringList{o["name"].toString(),
					   shared.size() > 1 ? loc("共有  ", "Shared  ") + shared.join(" / ") : ""});
		row->setData(0, Qt::UserRole, key);
		row->setCheckState(0, selected.contains(key) ? Qt::Checked : Qt::Unchecked);
	}
	tree->expandAll();
	col->addWidget(new QLabel(loc(
		"位置と表示は配置ごとに変わります。\n音量・本文・メディア操作は共有先にも反映されます。",
		"Position and visibility apply to each scene item.\nVolume, text and media controls affect every use of this source.")));
	auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	buttons->button(QDialogButtonBox::Ok)->setText(loc("選択を反映", "Apply selection"));
	QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
	QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
	col->addWidget(buttons);
	dialog.resize(540, 430);
	if (!dialog.exec())
		return false;
	selected.clear();
	for (auto g : groups)
		for (int j = 0; j < g->childCount(); ++j) {
			auto row = g->child(j);
			if (row->checkState(0) == Qt::Checked)
				selected.insert(row->data(0, Qt::UserRole).toString());
		}
	return true;
}
} // namespace bc
