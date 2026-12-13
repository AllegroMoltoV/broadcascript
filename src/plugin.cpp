#include <obs-module.h>
#include <util/config-file.h>
#include "player.hpp"
#include <QtWidgets/QtWidgets>
OBS_DECLARE_MODULE()
MODULE_EXPORT const char *obs_module_description(void)
{
	return "Broadcascript — script animation, narration and recording.";
}
namespace bc {
class Dock : public QWidget {
	enum State { Idle, Preparing, Waiting, Playing, Stopping };
	uint64_t lastFrame = 0;
	int framesToPrepare = 0;
	bool recordAfterPrepare = false;
	State state = Idle;
	bool owned = false;
	bool requesting = false, accepted = false;
	QString root, data, reason;
	QByteArray saved;
	std::unique_ptr<Player> player;
	QElapsedTimer clock;
	QTimer tick, poll;
	QLabel *status = new QLabel("作品フォルダーを選択してください");
	QLineEdit *folder = new QLineEdit;
	QPlainTextEdit *editor = new QPlainTextEdit;
	QPushButton *stop = nullptr;
	QVector<QPushButton *> actions;
	void message(QString s)
	{
		status->setText(s);
		blog(LOG_INFO, "[Broadcascript] %s", s.toUtf8().constData());
	}
	QString file() { return root + "/main.js"; }
	void busy(bool b)
	{
		for (auto button : actions)
			button->setDisabled(b);
		stop->setEnabled(b);
		editor->setReadOnly(b);
		folder->setReadOnly(b);
	}
	void save()
	{
		require(!root.isEmpty(), "作品を開いてください");
		require(readFile(file()) == saved,
			"外部で変更されています。編集内容を退避して作品を開き直してください");
		auto next = editor->toPlainText().toUtf8();
		if (next != saved) {
			saveFile(file(), next);
			saved = next;
		}
		editor->document()->setModified(false);
	}
	void refresh()
	{
		require(!root.isEmpty(), "作品を開いてください");
		Media m;
		m.scan(root, false);
		auto json = Inventory().json(m);
		saveFile(root + "/scene.json", QJsonDocument(json).toJson());
		message(QString("素材一覧を更新しました　%1 ファイル").arg(m.files.size()));
	}
	void open()
	{
		if (editor->document()->isModified() &&
		    QMessageBox::question(this, "Broadcascript", "未保存の変更を破棄しますか？") != QMessageBox::Yes)
			return;
		auto dir = QFileDialog::getExistingDirectory(this, "新規の空フォルダーまたは既存の作品を選択", root);
		if (dir.isEmpty())
			return;
		project(dir);
	}
	void project(QString dir)
	{
		QDir d(dir);
		require(!dir.startsWith("//"), "ローカルの作品フォルダーを使用してください");
		if (d.exists("main.js")) {
			require(d.exists("images") && d.exists("audio") &&
					!QFileInfo(d.filePath("main.js")).isSymLink(),
				"Broadcascriptの作品を指定してください");
		} else {
			require(d.isEmpty(), "新規作品には空フォルダーを選択してください");
			for (QString path :
			     {"images", "audio", ".agents/skills/broadcascript", ".claude/skills/broadcascript"})
				require(d.mkpath(path), "フォルダーを作成できません");
			for (QString tool : {".agents", ".claude"})
				saveFile(d.filePath(tool + "/skills/broadcascript/SKILL.md"),
					 readFile(data + "/SKILL.md"));
			saveFile(d.filePath("main.js"),
				 "// Broadcascript\n// images/ と audio/ に素材を入れて素材一覧を更新してください。\n");
		}
		require(!QFileInfo(d.filePath("scene.json")).isSymLink(), "素材一覧のリンクは使用できません");
		auto contents = readFile(d.filePath("main.js"));
		root = dir;
		folder->setText(QDir::toNativeSeparators(root));
		saved = contents;
		editor->setPlainText(QString::fromUtf8(saved));
		refresh();
	}
	void sync()
	{
		if (state != Idle || root.isEmpty())
			return;
		auto latest = readFile(file());
		if (latest == saved)
			return;
		require(!editor->document()->isModified(), "外部変更と未保存の編集が競合しています");
		saved = latest;
		editor->setPlainText(QString::fromUtf8(saved));
		message("外部の変更を読み込みました");
	}
	void finish(QString msg)
	{
		tick.stop();
		state = Idle;
		owned = false;
		player.reset();
		busy(false);
		message(msg);
	}
	void halt(QString msg)
	{
		if (state == Idle || state == Stopping)
			return;
		reason = msg;
		if (state == Waiting) {
			message("録画開始の応答を待って中止します");
			return;
		}
		if (owned && obs_frontend_recording_active()) {
			state = Stopping;
			tick.stop();
			obs_frontend_recording_stop();
		} else
			finish(msg);
	}
	void start(bool record, bool validate)
	{
		require(state == Idle && !obs_frontend_recording_active() && !obs_frontend_streaming_active() &&
				!obs_frontend_virtualcam_active() && !obs_frontend_replay_buffer_active(),
			"他の出力を終了してください");
		require(!obs_frontend_preview_program_mode_active(), "スタジオモードを解除してください");
		save();
		if (record) {
			auto profile = obs_frontend_get_profile_config();
			bool advanced = qstricmp(config_get_string(profile, "Output", "Mode"), "Advanced") == 0;
			auto mask = config_get_uint(profile, advanced ? "AdvOut" : "SimpleOutput", "RecTracks");
			QStringList routes;
			for (int i = 1; i < MAX_CHANNELS; i++) {
				OBSSourceAutoRelease s = obs_get_output_source(i);
				if (s.Get() && !obs_source_muted(s) &&
				    (!mask || (obs_source_get_audio_mixers(s) & mask)))
					routes << nameOf(s);
			}
			QString msg = "録画トラックとモニター音の重複にご注意ください。";
			if (!routes.empty())
				msg += "\n同時に収録される可能性がある音源\n" + routes.join("\n");
			if (QMessageBox::question(this, "録画する音声", msg + "\n録画を開始しますか？",
						  QMessageBox::Yes | QMessageBox::No,
						  QMessageBox::No) != QMessageBox::Yes)
				return;
			require(!obs_frontend_recording_active() && !obs_frontend_streaming_active(),
				"別の出力が開始されました");
		}
		auto p = std::make_unique<Player>();
		p->prepare(root, data, saved);
		auto len = p->timeline.end;
		if (validate) {
			message(QString("検証完了　%1秒").arg(len, 0, 'f', 2));
			return;
		}
		player = std::move(p);
		reason.clear();
		busy(true);
		if (!record && player->track.src.Get())
			obs_source_set_monitoring_enabled(player->track.src, true);
		// Wait for the first source update and the following rendered frame.
		state = Preparing;
		recordAfterPrepare = record;
		lastFrame = obs_get_video_frame_time();
		framesToPrepare = 2;
		clock.start();
		tick.start();
		message("描画を準備しています");
	}
	void prepared()
	{
		require(!obs_frontend_recording_active() && !obs_frontend_streaming_active() &&
				!obs_frontend_virtualcam_active() && !obs_frontend_replay_buffer_active(),
			"他の出力が開始されました");
		clock.restart();
		state = recordAfterPrepare ? Waiting : Playing;
		if (recordAfterPrepare) {
			message("録画開始を待っています");
			accepted = false;
			requesting = true;
			obs_frontend_recording_start();
			requesting = false;
			if (state == Waiting && !accepted)
				finish("録画開始に失敗しました");
		} else
			message("再生中");
	}
	void step()
	{
		double t = clock.elapsed() / 1000.;
		if (state == Preparing) {
			if (t > 10) {
				finish("描画の準備がタイムアウトしました");
				return;
			}
			auto frame = obs_get_video_frame_time();
			if (frame != lastFrame) {
				lastFrame = frame;
				if (--framesToPrepare == 0)
					prepared();
			}
			return;
		}
		if (state == Waiting) {
			if (t > 10)
				finish("録画開始を確認できません。OBSの録画状態をご確認ください");
			return;
		}
		if (state != Playing)
			return;
		if (owned && !obs_frontend_recording_active()) {
			state = Stopping;
			return;
		}
		player->step(t);
		if (t >= player->timeline.end + 0.10) {
			halt("完了");
			return;
		}
		status->setText(QString("%1　%2 / %3 s")
					.arg(owned ? "録画中" : "再生中")
					.arg(t, 0, 'f', 2)
					.arg(player->timeline.end, 0, 'f', 2));
	}
	static void eventCallback(obs_frontend_event e, void *arg)
	{
		auto self = static_cast<Dock *>(arg);
		if (e == OBS_FRONTEND_EVENT_EXIT || e == OBS_FRONTEND_EVENT_SCRIPTING_SHUTDOWN ||
		    e == OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGING) {
			if (self->state != Idle)
				self->finish("終了");
			return;
		}
		if (e == OBS_FRONTEND_EVENT_RECORDING_STARTING) {
			if (self->state == Waiting) {
				if (self->requesting)
					self->accepted = true;
				else
					self->finish("外部で録画が開始されました");
			} else if (self->state == Playing || self->state == Preparing)
				self->finish("外部で録画が開始されました");
		}
		if (e == OBS_FRONTEND_EVENT_RECORDING_STARTED && self->state == Waiting && self->accepted) {
			self->owned = true;
			self->state = Playing;
			self->clock.restart();
			if (!self->reason.isEmpty())
				self->halt(self->reason);
		} else if (e == OBS_FRONTEND_EVENT_RECORDING_STOPPING && self->owned) {
			self->owned = false;
			self->state = Stopping;
		} else if (e == OBS_FRONTEND_EVENT_RECORDING_STOPPED && self->state != Idle) {
			self->finish(self->reason.isEmpty() ? "録画停止" : self->reason);
		} else if (e == OBS_FRONTEND_EVENT_RECORDING_PAUSED && self->owned)
			self->halt("録画が一時停止されました");
	}
	template<class F> void guard(F f)
	{
		try {
			f();
		} catch (const std::exception &ex) {
			auto msg = QString::fromUtf8(ex.what());
			if (state != Idle)
				halt(msg);
			else if (status->text() != msg)
				message(msg);
		}
	}

public:
	Dock()
	{
		data = QDir::cleanPath(QString::fromUtf8(obs_get_module_data_path(obs_current_module())));
		setObjectName("BroadcascriptEditor");
		auto column = new QVBoxLayout(this);
		auto row = new QHBoxLayout;
		column->addLayout(row);
		auto button = [&](QString label, QString id, std::function<void()> fn) {
			auto b = new QPushButton(label);
			b->setObjectName(id);
			row->addWidget(b);
			actions.append(b);
			connect(b, &QPushButton::clicked, this, [this, fn] { guard(fn); });
			return b;
		};
		button("作品を開く / 作成", "open", [this] { open(); })->setIcon(QIcon(data + "/icon.svg"));
		button("素材更新", "refresh", [this] { refresh(); });
		button("AIに依頼", "copy", [this] {
			refresh();
			QApplication::clipboard()->setText(
				"Broadcascriptスキルでscene.jsonの素材を確認して、main.jsに演出を作成してください。");
			message("作品フォルダーをCodexまたはClaude Codeで開き、コピーした依頼文を貼り付けてください");
		});
		folder->setPlaceholderText("作品フォルダーのパスを貼り付けて Enter");
		connect(folder, &QLineEdit::returnPressed, this, [this] {
			guard([this] {
				require(state == Idle && !editor->document()->isModified(),
					"先に保存して再生を停止してください");
				auto dir = QDir::fromNativeSeparators(folder->text().trimmed());
				require(QDir::isAbsolutePath(dir) && QDir(dir).exists(),
					"作品のフルパスを指定してください");
				project(dir);
			});
		});
		column->addWidget(folder);
		editor->setObjectName("mainJS");
		editor->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
		editor->setPlaceholderText("main.js");
		column->addWidget(editor);
		row = new QHBoxLayout;
		column->addLayout(row);
		button("保存", "save", [this] {
			save();
			message("保存しました");
		});
		button("検証", "check", [this] { start(false, true); });
		button("▶ 再生", "play", [this] { start(false, false); });
		stop = button("■ 停止", "stop", [this] { halt("停止しました"); });
		actions.removeLast();
		button("● 録画", "record", [this] { start(true, false); });
		status->setObjectName("status");
		status->setWordWrap(true);
		status->setTextFormat(Qt::PlainText);
		column->addWidget(status);
		busy(false);
		tick.setInterval(8);
		tick.setTimerType(Qt::PreciseTimer);
		connect(&tick, &QTimer::timeout, this, [this] { guard([this] { step(); }); });
		connect(&poll, &QTimer::timeout, this, [this] { guard([this] { sync(); }); });
		poll.start(800);
		obs_frontend_add_event_callback(eventCallback, this);
	}
	~Dock() { obs_frontend_remove_event_callback(eventCallback, this); }
};
} // namespace bc
bool obs_module_load(void)
{
	bc::registerTrack();
	auto dock = new bc::Dock;
	if (obs_frontend_add_dock_by_id("broadcascript", "Broadcascript", dock))
		return true;
	delete dock;
	return false;
}
