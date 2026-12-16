#include <obs-module.h>
#include <util/config-file.h>
#include "dialogs.hpp"
#include "editor.hpp"
OBS_DECLARE_MODULE()
MODULE_EXPORT const char *obs_module_description(void)
{
	return "Broadcascript — script animations, audio playback, and captions in OBS Studio.";
}
namespace bc {
class ChatInput : public QPlainTextEdit {
	bool composing = false;
	const QString hint = loc("作りたい映像や修正内容を入力", "Describe your video or a change");
	void inputMethodEvent(QInputMethodEvent *e) override
	{
		composing = !e->preeditString().isEmpty();
		setPlaceholderText(composing ? QString() : hint);
		QPlainTextEdit::inputMethodEvent(e);
	}
	void keyPressEvent(QKeyEvent *e) override
	{
		if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) {
			if (composing) {
				QGuiApplication::inputMethod()->commit();
				return;
			}
			auto mods = e->modifiers() & ~Qt::KeypadModifier;
			if (mods == Qt::ControlModifier) {
				if (!e->isAutoRepeat())
					submit();
				return;
			}
			if (!mods || mods == Qt::ShiftModifier) {
				insertPlainText("\n");
				return;
			}
		}
		QPlainTextEdit::keyPressEvent(e);
	}

public:
	std::function<void()> submit;
	ChatInput()
	{
		setObjectName("prompt");
		setPlaceholderText(hint);
	}
};
struct RecordingSettings {
	config_t *profile = obs_frontend_get_profile_config();
	bool advanced = profile && QString::fromUtf8(config_get_string(profile, "Output", "Mode"))
						   .compare("Advanced", Qt::CaseInsensitive) == 0;
	const char *section = advanced ? "AdvOut" : "SimpleOutput";
	bool custom = advanced && QString::fromUtf8(config_get_string(profile, section, "RecType"))
						  .compare("FFmpeg", Qt::CaseInsensitive) == 0;
	bool url = custom && !config_get_bool(profile, section, "FFOutputToFile");

	QString path() const
	{
		return QString::fromUtf8(config_get_string(profile, section,
							   custom     ? "FFFilePath"
							   : advanced ? "RecFilePath"
								      : "FilePath"));
	}
	QString format() const
	{
		if (custom)
			return QString::fromUtf8(config_get_string(profile, section, "FFExtension"));
		if (!advanced && QString::fromUtf8(config_get_string(profile, section, "RecQuality")) == "Lossless")
			return "avi";
		auto value = QString::fromUtf8(config_get_string(profile, section, "RecFormat2"));
		if (value == "mp4" && config_get_bool(profile, "Video", "AutoRemux"))
			return loc("mkv（録画後にmp4へ自動変換）", "mkv (converted to mp4 after recording)");
		return value;
	}
	static QString urlHelp()
	{
		return loc(
			"OBSが映像をURLに送信する設定になっているため、Broadcascriptから録画を開始できません。\n"
			"録画するには、映像をファイルに保存する設定が必要です。\n\n"
			"1. OBSの「設定」→「出力」→「録画」を開きます。\n"
			"2. 「FFmpeg出力の種類」を「ファイルに出力」に変更します。\n"
			"3. 保存先を指定し、「OK」を押します。",
			"Broadcascript cannot start recording because OBS is set to send video to a URL.\nChoose a local file instead.\n\n1. In OBS, open Settings → Output → Recording.\n2. Set FFmpeg Output Type to Output to File.\n3. Choose a folder and click OK.");
	}
};
class Dock : public QWidget {
	enum State { Idle, Preparing, Waiting, Playing, Stopping };
	uint64_t lastFrame = 0;
	int framesToPrepare = 0;
	bool recordAfterPrepare = false, livePlayback = false;
	quint64 streamStarts = 0;
	State state = Idle;
	bool owned = false, requesting = false, accepted = false, syncing = false;
	QString root, data, reason, config, keyFile;
	QByteArray saved;
	QSet<QString> selected, requestSelection;
	std::unique_ptr<QSettings> settings;
	std::unique_ptr<Player> player, held;
	bool normalEnd = false;
	QElapsedTimer clock;
	bool firstFrame = false;
	QTimer tick, poll, autosave, scanLater, answer, draftSave;
	QFileSystemWatcher watcher;
	QLabel *status = new QLabel(loc("待機中", "Ready")), *fileState = new QLabel, *selectionHint = new QLabel;
	QLineEdit *folder = new QLineEdit;
	ScriptEditor *editor = new ScriptEditor;
	QPushButton *stop = nullptr, *setup = nullptr, *send = nullptr;
	QVector<QPushButton *> actions;
	QStackedWidget *pages = new QStackedWidget;
	QTabWidget *tabs = new QTabWidget;
	QPushButton *projects = new QPushButton;
	QMenu *menu = new QMenu(this);
	QProgressBar *progress = new QProgressBar;
	QListWidget *sources = new QListWidget;
	Files *assets = new Files;
	QTextBrowser *chat = new QTextBrowser;
	ChatInput *prompt = new ChatInput;
	QWidget *intro = new QWidget;
	QLabel *waiting = new QLabel;
	QPushButton *recordButton = nullptr;
	QCheckBox *loop = new QCheckBox(loc("ループ再生", "Loop"));
	QCheckBox *hold = new QCheckBox;
	QPushButton *restoreNow = nullptr;
	QLabel *holding = new QLabel;
	QLabel *live =
		new QLabel(loc("配信中 · 演出は視聴者にも届きます", "Live · Viewers will see and hear playback"));
	int dots = 0;
	QString history, base, requestRoot, pendingRequest;
	std::future<QJsonObject> result;
	quint64 version = 0, requestVersion = 0;
	bool sending = false, blocked = false, dirty = false, promptDirty = false;
	bool followChat = true, startFailed = false;

	QJsonObject inventory;
	QString file() const { return root + "/main.js"; }
	QString recoveryFile(const QString &path) const
	{
		return config + "/draft-" +
		       QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha256).toHex() + ".js";
	}
	void protectDraft(const QByteArray &bytes)
	{
		try {
			saveFile(recoveryFile(root), bytes);
		} catch (const std::exception &) {
			throw std::runtime_error(loc(
				"OBSの設定フォルダーに編集中のスクリプトを退避できません。"
				"OBSを終了する前に内容を別のファイルへコピーし、空き容量と書き込み権限を確認してください。",
				"Could not back up your script in the OBS settings folder. Copy your edits to another file before closing OBS. Check available space and write permissions."));
		}
	}
	void clearDraft()
	{
		auto path = recoveryFile(root);
		require(!QFile::exists(path) || QFile::remove(path),
			loc("解決済みの退避ファイルを削除できません。次回の比較で保存済みの内容を確認してください。\n",
			    "Could not remove the backup. Check the saved version the next time you compare scripts.\n") +
				path);
	}
	QString selectionKey() const
	{
		return "sources/" +
		       QString::fromLatin1(QCryptographicHash::hash(root.toUtf8(), QCryptographicHash::Sha256).toHex());
	}
	QString promptFile(const QString &path) const
	{
		return config + "/prompt-" +
		       QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha256).toHex() + ".dpapi";
	}
	QString readPrompt(const QString &path) const
	{
		QFile f(promptFile(path));
		if (!f.exists())
			return {};
		try {
			if (f.open(QIODevice::ReadOnly)) {
				auto bytes = f.readAll();
				if (f.error() == QFileDevice::NoError)
					return QString::fromUtf8(protectLocalData(bytes, false));
			}
		} catch (const std::exception &) {
		}
		throw std::runtime_error(loc(
			"AIチャットの下書きを復元できません。保存時と同じWindowsアカウントで開き、読み取り権限を確認してください。",
			"Could not restore your AI Chat draft. Use the same Windows account and check read permissions."));
	}
	void savePrompt()
	{
		if (root.isEmpty() || !promptDirty)
			return;
		draftSave.stop();
		auto path = promptFile(root);
		try {
			if (prompt->document()->isEmpty())
				require(!QFile::exists(path) || QFile::remove(path),
					loc("下書きを削除できません。", "Could not remove the draft."));
			else
				saveFile(path, protectLocalData(prompt->toPlainText().toUtf8(), true));
		} catch (const std::exception &) {
			throw std::runtime_error(loc(
				"AIチャットの下書きを保存できません。入力内容を別の場所にコピーし、OBSの設定フォルダーの書き込み権限と空き容量を確認してください。",
				"Could not save your AI Chat draft. Copy the text elsewhere. Check available space and write permissions for the OBS settings folder."));
		}
		promptDirty = false;
	}
	void appendPrompt(const QString &text)
	{
		auto cursor = prompt->textCursor();
		cursor.movePosition(QTextCursor::End);
		cursor.insertText((cursor.position() ? QStringLiteral("\n\n") : QString()) + text);
		prompt->setTextCursor(cursor);
		prompt->setFocus();
	}
	void message(QString s)
	{
		startFailed = false;
		status->setText(s);
	}
	void scriptUpdated()
	{
		if (startFailed)
			message(loc("待機中", "Ready"));
	}
	void error(QString msg, bool script = false)
	{
		auto box = new QMessageBox(QMessageBox::Warning,
					   script ? loc("再生できません", "Playback failed") : "Broadcascript", msg,
					   QMessageBox::Close, this);
		box->setAttribute(Qt::WA_DeleteOnClose);
		box->setTextFormat(Qt::PlainText);
		auto copy = box->addButton(loc("詳細をコピー", "Copy details"), QMessageBox::ActionRole);
		connect(copy, &QPushButton::clicked, this, [=] { QApplication::clipboard()->setText(msg); });
		if (script) {
			auto ask = box->addButton(loc("AIに修正を依頼", "Ask AI to fix"), QMessageBox::ActionRole);
			connect(ask, &QPushButton::clicked, this, [=] {
				tabs->setCurrentIndex(0);
				appendPrompt(loc("このエラーを修正してください。\n", "Please fix this error.\n") + msg);
			});
			auto match = QRegularExpression("(?:<anonymous>|anonymous|main\\.js):(\\d+)").match(msg);
			int n = match.hasMatch() ? match.captured(1).toInt() : 0;
			if (n > 0 && n <= editor->blockCount()) {
				auto jump = box->addButton(loc("該当行を開く", "Go to line"), QMessageBox::ActionRole);
				connect(jump, &QPushButton::clicked, this, [=] {
					tabs->setCurrentIndex(1);
					editor->setTextCursor(
						QTextCursor(editor->document()->findBlockByNumber(n - 1)));
					editor->setFocus();
				});
			}
		}
		box->open();
	}
	template<class F> void ui(F f)
	{
		try {
			f();
		} catch (const std::exception &e) {
			error(QString::fromUtf8(e.what()));
		}
	}
	void updateRecordButton()
	{
		if (!recordButton)
			return;
		if (held)
			holding->setText(obs_frontend_streaming_active() || obs_frontend_recording_active()
				? loc("画面を維持中です。配信と録画が両方止まると元に戻ります。",
				      "Holding the screen until streaming and recording have both stopped.")
				: loc("画面を維持中です。次の再生・録画の前に元に戻ります。",
				      "Holding the screen until the next playback or recording."));
		RecordingSettings output;
		bool streaming = obs_frontend_streaming_active();
		live->setVisible(streaming);
		recordButton->setEnabled(output.profile && !output.url && state == Idle && !sending && !streaming);
		QString hint;
		if (streaming)
			hint = obs_frontend_recording_active()
				       ? loc("OBSで録画中です。録画の停止にはOBSの「録画終了」を使ってください。",
					     "OBS is recording. Use Stop Recording in OBS to end the recording.")
				       : loc("配信中の録画はOBSで操作します。OBSの「コントロール」で「録画開始」を押してください。",
					     "While live, use Start Recording in the OBS Controls dock.");
		else if (output.url)
			hint = RecordingSettings::urlHelp();
		recordButton->setToolTip(hint);
	}
	void busy(bool b)
	{
		for (auto button : actions)
			button->setDisabled(b);
		projects->setEnabled(!b && !sending);
		stop->setEnabled(b);
		loop->setEnabled(!b);
		hold->setEnabled(!b);
		updateRecordButton();
		stop->setText(b && recordAfterPrepare ? loc("■ 録画を停止", "■ Stop recording")
						      : loc("■ 停止", "■ Stop"));
	}
	void loadText(QByteArray value)
	{
		QSignalBlocker lock(editor);
		saved = value;
		editor->setPlainText(QString::fromUtf8(value));
		editor->resetCheck();
		scriptUpdated();
		dirty = false;
		++version;
		blocked = false;
		fileState->setText(loc("保存済み", "Saved"));
	}
	void sync(bool flush = false, bool closing = false)
	{
		if (root.isEmpty() || syncing)
			return;
		QScopedValueRollback<bool> lock(syncing, true);
		auto latest = readFile(localFile(root, "main.js"));
		auto ours = editor->toPlainText().toUtf8();
		if (blocked || latest != saved) {
			if (!dirty || latest == ours) {
				if (blocked)
					clearDraft();
				loadText(latest);
				fileState->setText(loc("外部の変更を反映済み", "External changes loaded"));
				return;
			}
			if (closing || (blocked && !flush))
				return;
			blocked = true;
			autosave.stop();
			fileState->setText(loc("競合中", "Conflict"));
			QString warning;
			try {
				protectDraft(ours);
			} catch (const std::exception &e) {
				warning = QString::fromUtf8(e.what());
			}
			int take = compareScripts(this, QString::fromUtf8(ours), QString::fromUtf8(latest), warning);
			if (!take) {
				if (!warning.isEmpty())
					fileState->setText(loc("競合中・退避失敗", "Conflict · Backup failed"));
				return;
			}
			require(readFile(localFile(root, "main.js")) == latest,
				loc("比較中に外部で変更がありました。再生ボタンを押して、もう一度比較してください。",
				    "The file changed during comparison. Click Play to compare again."));
			if (take == 2) {
				loadText(latest);
				clearDraft();
				return;
			}
			flush = true;
		}
		if (flush && dirty) {
			if (ours != latest) {
				require(ours.size() < qsizetype(capacity),
					loc("スクリプトを保存できません。2 MiB未満に短くしてください。",
					    "Could not save the script. Reduce its size to less than 2 MiB."));
				require(readFile(localFile(root, "main.js")) == latest,
					loc("保存直前に外部でファイルが変更されました。もう一度操作し、比較画面で残す内容を選んでください。",
					    "The file changed just before saving. Try again and choose the version to keep."));
				saveFile(file(), ours);
				saved = ours;
			}
			dirty = false;
			scriptUpdated();
			fileState->setText(loc("保存済み", "Saved"));
			if (blocked) {
				blocked = false;
				clearDraft();
			}
		}
	}
	void save()
	{
		require(!root.isEmpty(), loc("プロジェクトを開いてください", "Open a project first."));
		sync(true);
		require(!syncing && !dirty,
			loc("編集中の内容と外部の変更が競合しています。もう一度操作し、比較画面で残す内容を選んでください。",
			    "Your edits conflict with changes on disk. Try again and choose the version to keep."));
	}
	void refresh()
	{
		if (root.isEmpty())
			return;
		Media media;
		media.scan(root, false);
		references(media, root);
		Inventory inv;
		inv.restrictTo(selected);
		inventory = inv.json(media);
		auto index = root + "/scene.json";
		require(!QFileInfo(index).isSymLink(),
			loc("素材一覧を更新できません。プロジェクト内のscene.jsonに設定したリンクを外してください。",
			    "Could not update the asset list. Remove the link at scene.json in the project folder."));
		auto bytes = QJsonDocument(inventory).toJson();
		if (!QFile::exists(index) || readFile(index) != bytes)
			saveFile(index, bytes);
		assets->clear();
		for (auto v : media.list) {
			auto o = v.toObject();
			auto key = o["path"].toString();
			auto label = key;
			if (o.contains("seconds"))
				label += "   " + durationText(o["seconds"].toDouble());
			if (o.contains("width"))
				label += QString("   %1×%2").arg(o["width"].toInt()).arg(o["height"].toInt());
			auto it = new QListWidgetItem(label, assets);
			it->setData(Qt::UserRole, key);
			if (key.startsWith("images/"))
				it->setIcon(QIcon(root + "/" + key));
		}
		sources->clear();
		for (auto entry : inv.list) {
			auto o = entry.toObject();
			auto item = new QListWidgetItem(o["scene"].toString() + " / " + o["name"].toString(), sources);
			item->setData(Qt::UserRole, o["key"].toString());
		}
		selectionHint->setText(
			selected.size() > inv.list.size()
				? loc("選んだソースの一部が見つかりません。「OBSから選択」で選び直してください。",
				      "Some selected sources are missing. Select them again using Choose from OBS.")
				: loc("ダブルクリックでキーをコピー", "Double-click to copy the key"));
		QStringList watch{root};
		for (QString dir : {"images", "audio", "texts", "videos"})
			if (QDir(root + "/" + dir).exists())
				watch << root + "/" + dir;
		for (auto entry : media.list)
			watch << root + "/" + entry.toObject()["path"].toString();
		auto prev = watcher.directories() + watcher.files();
		for (auto p : prev)
			if (!watch.contains(p))
				watcher.removePath(p);
		for (auto p : watch)
			if (!prev.contains(p))
				watcher.addPath(p);
	}
	void choose()
	{
		QSet<QString> keys = selected;
		if (!selectItems(this, keys) || keys == selected)
			return;
		selected = keys;
		settings->setValue(selectionKey(), QStringList(selected.begin(), selected.end()));
		refresh();
	}
	void addFile(const QString &path)
	{
		QFileInfo f(path);
		auto sub = category(f.suffix());
		require(!sub.isEmpty() && f.isFile() && !f.isSymLink(),
			loc("このファイルを追加できません。ヘルプの対応形式を確認し、リンク先の実ファイルを選んでください。対象　",
			    "Cannot add this file. Check supported formats in Help and select an actual file instead of a link.\n") +
				f.fileName());
		auto dir = root + "/" + sub;
		require(QDir().mkpath(dir) && QDir(dir).canonicalPath() == dir,
			loc("素材の保存先を作成できません。プロジェクト内のフォルダーと書き込み権限を確認してください。",
			    "Cannot create the asset folder. Check the project folders and write permissions."));
		auto dest = dir + "/" + f.fileName();
		if (f.absoluteFilePath() == dest)
			return;
		require(!QFile::exists(dest),
			loc("同名のファイルがあるため追加できません。追加するファイルの名前を変えてください。対象　",
			    "A file with this name already exists. Rename the incoming file and try again.\n") +
				f.fileName());
		require(QFile::copy(path, dest),
			loc("ファイルをコピーできません。プロジェクトの書き込み権限と空き容量を確認してください。対象　",
			    "Cannot copy the file. Check write permissions and available space.\n") +
				f.fileName());
	}
	void addFiles(const QStringList &paths)
	{
		QStringList added, failed;
		for (const auto &path : paths) {
			try {
				addFile(path);
				added << QFileInfo(path).fileName();
			} catch (const std::exception &ex) {
				failed << QString::fromUtf8(ex.what());
			}
		}
		refresh();
		if (!failed.isEmpty()) {
			QString result;
			if (!added.isEmpty())
				result = loc("プロジェクトにあるファイル\n", "Files in the project\n") +
					 added.join("\n") + "\n\n";
			error(result + loc("追加できなかったファイル\n", "Files not added\n") + failed.join("\n"));
		}
	}
	void pick()
	{
		addFiles(QFileDialog::getOpenFileNames(
			this, loc("ファイルを追加", "Add files"), {},
			loc("素材 (*.png *.jpg *.jpeg *.wav *.mp3 *.txt *.md *.mov *.mp4 *.mkv)",
			    "Assets (*.png *.jpg *.jpeg *.wav *.mp3 *.txt *.md *.mov *.mp4 *.mkv)")));
	}
	void makeProject()
	{
		QDialog d(this);
		d.setWindowTitle(loc("新しいプロジェクトを作る", "New project"));
		auto col = new QVBoxLayout(&d);
		auto name = new QLineEdit;
		name->setObjectName("projectName");
		col->addWidget(new QLabel(loc("プロジェクト名", "Project name")));
		col->addWidget(name);
		auto row = new QHBoxLayout;
		col->addWidget(new QLabel(loc("保存場所", "Location")));
		col->addLayout(row);
		auto location = new QLineEdit(
			settings->value("location", QStandardPaths::writableLocation(QStandardPaths::MoviesLocation) +
							    "/Broadcascript")
				.toString());
		location->setObjectName("projectLocation");
		row->addWidget(location);
		connect(action(row, loc("参照", "Browse")), &QPushButton::clicked, &d, [&] {
			auto p = QFileDialog::getExistingDirectory(&d, loc("保存場所", "Location"), location->text());
			if (!p.isEmpty())
				location->setText(p);
		});
		auto path = new QLabel;
		path->setWordWrap(true);
		path->setTextFormat(Qt::PlainText);
		col->addWidget(path);
		auto update = [=] {
			path->setText(
				QDir::toNativeSeparators(QDir(location->text()).filePath(name->text().trimmed())));
		};
		connect(location, &QLineEdit::textChanged, &d, update);
		connect(name, &QLineEdit::textChanged, &d, update);
		auto btn = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
		btn->button(QDialogButtonBox::Ok)->setText(loc("作成", "Create"));
		col->addWidget(btn);
		connect(btn, &QDialogButtonBox::accepted, &d, &QDialog::accept);
		connect(btn, &QDialogButtonBox::rejected, &d, &QDialog::reject);
		d.resize(480, 200);
		if (!d.exec())
			return;
		auto leaf = name->text().trimmed(), dir = QDir::fromNativeSeparators(location->text());
		require(!leaf.isEmpty() && !leaf.contains(QRegularExpression(R"([\\/:*?"<>|])")) &&
				!leaf.endsWith('.') && QDir::isAbsolutePath(dir) && !dir.startsWith("//"),
			loc("プロジェクトを作成できません。名前にパスの区切り文字や末尾のピリオドを使わず、「参照」でこのPCの保存先を選んでください。",
			    "Cannot create the project. Remove path separators and trailing periods from the name, then browse to a local folder."));
		if (!root.isEmpty())
			save();
		auto target = QDir(dir).filePath(leaf);
		require(!QFileInfo::exists(target) && QDir().mkpath(target),
			loc("新しいフォルダーを作成できません。同名のフォルダーと保存場所を確認してください。",
			    "Cannot create a new folder. Check the location and choose a name that is not already in use."));
		QDir dest(target);
		for (QString path : {"images", "audio", "texts", "videos", ".agents/skills/broadcascript",
				     ".claude/skills/broadcascript"})
			require(dest.mkpath(path),
				loc("プロジェクトのフォルダーを作成できません。保存先の書き込み権限と空き容量を確認してください。対象　",
				    "Cannot create the project folder. Check write permissions and available space.\n") +
					path);
		for (QString tool : {".agents", ".claude"})
			saveFile(dest.filePath(tool + "/skills/broadcascript/SKILL.md"), readFile(data + "/SKILL.md"));
		saveFile(dest.filePath("main.js"), "// Broadcascript\n");
		settings->setValue("location", dir);
		project(target);
	}
	void resetChat()
	{
		history.clear();
		chat->clear();
		followChat = true;
		intro->show();
		++version;
	}
	void project(QString dir)
	{
		require(state == Idle && !sending,
			loc("再生またはAIの応答が終わってから切り替えてください。",
			    "Wait for playback or the AI response to finish before switching projects."));
		if (!root.isEmpty())
			save();
		autosave.stop();
		dir = QDir::fromNativeSeparators(dir);
		require(QDir::isAbsolutePath(dir) && !dir.startsWith("//"),
			loc("この場所からプロジェクトを開けません。このPCのフォルダーを指定してください。",
			    "Cannot open a project here. Choose a local folder."));
		auto path = QDir(dir).canonicalPath();
		require(!path.isEmpty() && !path.startsWith("//") && QDir(path + "/audio").exists() &&
				QDir(path + "/images").exists(),
			loc("プロジェクトを開けません。main.jsとimages、audioフォルダーが入った場所を選んでください。",
			    "Select the project folder containing main.js and the images and audio folders."));
		auto bytes = readFile(localFile(path, "main.js"));
		QFile draft(recoveryFile(path));
		QByteArray pending;
		bool recover = draft.exists();
		if (recover) {
			require(draft.open(QIODevice::ReadOnly),
				loc("退避したスクリプトを開けません。読み取り権限を確認してください。",
				    "Cannot open the script backup. Check read permissions."));
			pending = draft.readAll();
			require(draft.error() == QFileDevice::NoError && pending.size() == draft.size(),
				loc("退避したスクリプトを読み込めません。ファイルを確認してください。\n",
				    "Cannot read the script backup. Check the file.\n") +
					draft.fileName());
			draft.close();
		}
		savePrompt();
		auto draftText = readPrompt(path);
		releaseScreen();
		root = path;
		loop->setChecked(settings->value(selectionKey() + "/loop", false).toBool());
		hold->setChecked(settings->value(selectionKey() + "/hold", false).toBool());
		auto keys = settings->value(selectionKey()).toStringList();
		selected = QSet<QString>(keys.begin(), keys.end());
		resetChat();
		prompt->setPlainText(draftText);
		promptDirty = false;
		loadText(bytes);
		folder->setText(root);
		projects->setText(QFileInfo(root).fileName());
		projects->setToolTip(root);
		auto recent = settings->value("recent").toStringList();
		recent.removeAll(root);
		recent.prepend(root);
		settings->setValue("recent", recent.mid(0, 10));
		settings->setValue("last", root);
		projects->show();
		pages->setCurrentIndex(1);
		tabs->setCurrentIndex(0);
		message(loc("待機中", "Ready"));
		progress->setValue(0);
		sources->clear();
		assets->clear();
		inventory = {};
		if (recover) {
			if (pending == bytes)
				clearDraft();
			else {
				loadText(pending);
				saved = bytes;
				dirty = blocked = true;
				fileState->setText(loc("競合中", "Conflict"));
				tabs->setCurrentIndex(1);
				QTimer::singleShot(0, this, [this, path] {
					if (root == path && blocked)
						ui([this] { sync(true); });
				});
			}
		}
		refresh();
	}
	void open()
	{
		auto path = QFileDialog::getExistingDirectory(this, loc("プロジェクトを開く", "Open project"), root);
		if (!path.isEmpty())
			project(path);
	}

	void updateKey()
	{
		auto has = QFileInfo::exists(keyFile);
		setup->setVisible(!has);
		prompt->setEnabled(has);
		send->setEnabled(has && !sending && !prompt->toPlainText().trimmed().isEmpty());
		updateRecordButton();
	}
	void preferences()
	{
		QDialog d(this);
		d.setWindowTitle(loc("Broadcascript 設定", "Broadcascript settings"));
		auto col = new QVBoxLayout(&d);
		auto label = new QLabel;
		col->addWidget(label);
		auto row = new QHBoxLayout;
		col->addLayout(row);
		auto change = action(row, loc("登録 / 変更", "Set / Change"));
		auto remove = action(row, loc("削除", "Remove"));
		auto update = [&] {
			bool has = QFileInfo::exists(keyFile);
			remove->setEnabled(!sending && has);
			change->setEnabled(!sending);
			label->setText(
				has ? loc("OpenAI APIキー　••••••••　設定済み", "OpenAI API key  ••••••••  Saved")
				    : loc("OpenAI APIキー　未設定", "OpenAI API key  Not set"));
			updateKey();
		};
		update();
		connect(change, &QPushButton::clicked, &d, [&] {
			ui([&] {
				if (keyDialog(&d, keyFile)) {
					resetChat();
					update();
				}
			});
		});
		connect(remove, &QPushButton::clicked, &d, [&] {
			ui([&] {
				if (QMessageBox::question(&d, loc("APIキーを削除", "Remove API key"),
							  loc("このPCに保存したキーを削除します。続けますか？",
							      "Remove the API key stored on this PC?")) !=
				    QMessageBox::Yes)
					return;
				require(QFile::remove(keyFile),
					loc("保存したAPIキーを削除できません。OBSの設定フォルダーの書き込み権限を確認してください。",
					    "Cannot remove the key. Check write permissions for the OBS settings folder."));
				resetChat();
				update();
			});
		});
		auto links = new QLabel(loc(
			"キーはこのPCに暗号化して保存します。<br><a href='https://platform.openai.com/api-keys'>APIキーを取得 ↗</a>　<a href='https://platform.openai.com/usage'>利用状況 ↗</a><br><br>使用モデル　GPT-6.1 Terra",
			"The key is encrypted on this PC.<br><a href='https://platform.openai.com/api-keys'>Get an API key ↗</a> · <a href='https://platform.openai.com/usage'>View usage ↗</a><br><br>Model  GPT-6.1 Terra"));
		links->setOpenExternalLinks(true);
		col->addWidget(links);
		connect(action(col, loc("AIへの送信内容について", "What is sent to OpenAI?")), &QPushButton::clicked,
			&d,
			[&] { QMessageBox::information(&d, loc("送信内容", "Data sent to OpenAI"), disclosure()); });
		auto confirm = new QCheckBox(loc("録画開始前に確認画面を表示する", "Confirm before recording"));
		confirm->setChecked(settings->value("confirm", true).toBool());
		connect(confirm, &QCheckBox::toggled, &d, [this](bool b) { settings->setValue("confirm", b); });
		col->addSpacing(12);
		col->addWidget(confirm);
		col->addWidget(new QLabel(
			loc("録画先と形式にはOBSの設定を使います。", "OBS controls the recording folder and format.")));
		connect(action(col, loc("閉じる", "Close")), &QPushButton::clicked, &d, &QDialog::accept);
		d.exec();
	}
	void post(QString msg, bool user = false)
	{
		QTextCursor c(chat->document());
		c.movePosition(QTextCursor::End);
		QTextBlockFormat block;
		block.setTopMargin(12);
		if (!chat->document()->isEmpty())
			c.insertBlock(block);
		if (user) {
			QTextTableFormat f;
			f.setAlignment(Qt::AlignRight);
			f.setBorder(0);
			f.setCellPadding(9);
			f.setCellSpacing(0);
			f.setWidth(QTextLength(QTextLength::PercentageLength, 87));
			auto cell = c.insertTable(1, 1, f)->cellAt(0, 0);
			auto color = chat->palette().color(QPalette::Text);
			color.setAlpha(36);
			auto format = cell.format();
			format.setBackground(color);
			cell.setFormat(format);
			c = cell.firstCursorPosition();
		}
		QTextCharFormat h;
		h.setFontWeight(QFont::Bold);
		c.insertText(user ? loc("あなた", "You") : "Broadcascript", h);
		c.insertBlock(QTextBlockFormat());
		c.insertText(msg, QTextCharFormat());
	}
	void startRequest()
	{
		if (sending || !send->isEnabled() || prompt->toPlainText().trimmed().isEmpty())
			return;
		save();
		refresh();
		auto encrypted = readFile(keyFile);
		auto task = prompt->toPlainText().trimmed();
		base = editor->toPlainText();
		requestVersion = version;
		requestSelection = selected;
		requestRoot = root;
		auto commands = QString::fromUtf8(readFile(data + "/SKILL.md")).section("Write synchronous", 1);
		auto snapshot = inventory;
		// Send scene names for selected placements only.
		QStringList names;
		for (auto v : snapshot["items"].toArray())
			names << v.toObject()["scene"].toString();
		names.removeDuplicates();
		snapshot["scenes"] = QJsonArray::fromStringList(names);
		auto dir = root, previous = history, script = base;
		result = std::async(std::launch::async, [=] {
			auto payload = compose(dir, snapshot, script, task, previous, commands);
			return responseDraft(requestAI(encrypted, payload));
		});
		pendingRequest = prompt->toPlainText();
		post(task, true);
		intro->hide();
		sending = true;
		prompt->clear();
		updateKey();
		projects->setEnabled(false);
		waiting->setText(loc("回答を生成しています…", "Generating a response…"));
		waiting->show();
		dots = 0;
		answer.start();
	}
	void checkAnswer()
	{
		if (!sending)
			return;
		if (result.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
			waiting->setText(loc("回答を生成しています", "Generating a response") +
					 QString(1 + (++dots / 3) % 3, QChar(japanese ? 0x30fb : 0x2e)));
			return;
		}
		answer.stop();
		waiting->hide();
		sending = false;
		updateKey();
		projects->setEnabled(state == Idle);
		try {
			auto reply = result.get();
			auto msg = reply["message"].toString().trimmed();
			auto script = reply["script"].toString();
			require(!msg.isEmpty() || (!script.trimmed().isEmpty() && script != base),
				loc("回答が空でした。もう一度依頼してください。",
				    "The response was empty. Please try again."));
			history += "\nUser: " + pendingRequest.trimmed() + "\nAssistant: " + msg;
			pendingRequest.clear();
			if (script.trimmed().isEmpty() || script == base) {
				post(msg);
				return;
			}
			auto bytes = script.toUtf8();
			require(bytes.size() < qsizetype(capacity),
				loc("AIのスクリプトが大きすぎて保存できません。2 MiB未満に収まるよう、短いスクリプトを依頼してください。",
				    "The generated script is too large to save. Ask for a shorter script under 2 MiB."));
			require(requestRoot == root && requestVersion == version && !dirty && !syncing && !blocked &&
					editor->toPlainText() == base && readFile(localFile(root, "main.js")) == saved,
				loc("依頼後の編集を保持しました。最新のスクリプトで再依頼してください。",
				    "Your edits after sending were kept. Try again with the current script."));
			require(requestSelection == selected,
				loc("依頼後にOBSソースの選択が変わったため、AIの変更を保存できません。「素材」で使うソースを確認してから再度依頼してください。",
				    "The OBS source selection changed after you sent the request. Check Assets and try again."));
			saveFile(file(), bytes);
			loadText(bytes);
			history += "\nEditor: Saved.";
			post((msg.isEmpty() ? QString() : msg + "\n\n") +
			     loc("✓ スクリプトを更新しました", "✓ Script updated"));
		} catch (const std::exception &e) {
			QString info = loc("スクリプトは更新されていません。\n", "The script was not updated.\n") +
				       QString::fromUtf8(e.what());
			if (pendingRequest.isEmpty()) {
				history += "\nEditor: No update was saved.";
			} else {
				info += loc("\n今回の依頼を次の会話には含めません。",
					    "\nThis request will be left out of later conversations.");
				if (prompt->document()->isEmpty())
					prompt->setPlainText(pendingRequest);
				else
					info += loc("再送する場合は上の依頼文をコピーしてください。",
						    " To retry, copy your request from the chat above.");
				pendingRequest.clear();
			}
			post(info);
		}
	}
	void completion(QString path, double seconds)
	{
		auto f = QFileInfo(path);
		if (path.isEmpty() || !f.isFile() || !f.size()) {
			error(loc(
				"OBSから通知された場所に録画ファイルを確認できません。OBSの「ファイル」→「録画を表示」で出力先を確認してください。",
				"Cannot find the recording reported by OBS. Open File → Show Recordings in OBS to check the folder."));
			return;
		}
		auto box = new QMessageBox(QMessageBox::Information, loc("録画完了", "Recording complete"),
					   loc("録画が完了しました\n", "Recording complete\n") + f.fileName() + "\n" +
						   QDir::toNativeSeparators(f.absolutePath()) +
						   loc("\n再生開始から録画停止の通知まで　",
						       "\nPlayback start to OBS stop notification  ") +
						   durationText(seconds),
					   QMessageBox::Close, this);
		box->setTextFormat(Qt::PlainText);
		box->setAttribute(Qt::WA_DeleteOnClose);
		auto add = [&](QString title, QString dest) {
			auto b = box->addButton(title, QMessageBox::ActionRole);
			connect(b, &QPushButton::clicked, this,
				[=] { QDesktopServices::openUrl(QUrl::fromLocalFile(dest)); });
		};
		add(loc("動画を開く", "Open video"), path);
		add(loc("保存先を開く", "Open folder"), f.absolutePath());
		box->open();
	}

	OBSOutputAutoRelease recording;
	std::atomic<int> resultCode{-1};
	static void onStop(void *arg, calldata_t *data)
	{
		static_cast<Dock *>(arg)->resultCode = int(calldata_int(data, "code"));
	}
	void detach()
	{
		if (recording.Get()) {
			signal_handler_disconnect(obs_output_get_signal_handler(recording), "stop", onStop, this);
			recording = nullptr;
		}
	}
	static void layoutCallback(obs_data_t *modules, bool saving, void *arg)
	{
		auto self = static_cast<Dock *>(arg);
		if (saving) {
			obs_data_erase(modules, "broadcascript");
			if (auto p = self->held ? self->held.get() : self->player.get())
				p->saveLayout(modules);
		} else {
			OBSDataAutoRelease layout = obs_data_get_obj(modules, "broadcascript");
			if (layout.Get()) {
				Player::loadLayout(layout);
				obs_data_erase(modules, "broadcascript");
			}
		}
	}
	void showHold(bool active)
	{
		loop->setVisible(!active);
		hold->setVisible(!active);
		holding->setVisible(active);
		restoreNow->setVisible(active);
		progress->setVisible(!active);
	}
	void releaseScreen()
	{
		if (!held)
			return;
		held.reset();
		showHold(false);
		message(loc("待機中", "Ready"));
		scanLater.start();
		obs_frontend_save();
	}
	void finish(QString msg, bool failed = false)
	{
		tick.stop();
		if (player && normalEnd && !failed && hold->isChecked() &&
		    (!recording.Get() || resultCode.load() == OBS_OUTPUT_SUCCESS) &&
		    (!livePlayback || obs_frontend_streaming_active() || obs_frontend_recording_active())) {
			player->freeze();
			held = std::move(player);
			showHold(true);
		}
		normalEnd = false;
		detach();
		progress->setValue(0);
		state = Idle;
		owned = false;
		livePlayback = false;
		player.reset();
		obs_frontend_save();
		scanLater.start();
		busy(false);
		message(msg);
		if (failed)
			error(msg);
	}
	void halt(QString msg, bool normal = false)
	{
		if (state == Idle || state == Stopping)
			return;
		normalEnd = normal && state == Playing && !firstFrame;
		reason = msg;
		if (state == Waiting) {
			message(loc("録画開始の応答を待って中止します",
				    "Waiting for OBS to start recording before stopping"));
			return;
		}
		if (owned && obs_frontend_recording_active()) {
			state = Stopping;
			tick.stop();
			obs_frontend_recording_stop();
		} else
			finish(msg);
	}
	void checkOutputs(bool record)
	{
		require(!obs_frontend_virtualcam_active() && !obs_frontend_replay_buffer_active(),
			loc("仮想カメラまたはリプレイバッファが動作中です。OBSで停止してからもう一度操作してください。",
			    "Stop the virtual camera and replay buffer in OBS and try again."));
		require(!obs_frontend_preview_program_mode_active(),
			loc("スタジオモードでは再生・録画を開始できません。OBSの「スタジオモード」を押して解除してください。",
			    "Playback and recording require Studio Mode to be off. Click Studio Mode in OBS to turn it off."));
		if (obs_frontend_streaming_active())
			require(!record, loc("配信中の録画はOBSの「コントロール」で操作してください。",
					     "While live, use the recording controls in OBS."));
		else
			require(!obs_frontend_recording_active(),
				loc("OBSで録画中です。録画を終了してからもう一度操作してください。",
				    "OBS is already recording. Stop recording in OBS and try again."));
	}
	void start(bool record)
	{
		RecordingSettings output;
		if (record) {
			require(output.profile,
				loc("OBSの録画設定を読み込めません。プロファイルを選び直してから録画してください。",
				    "Could not read the recording settings. Select the OBS profile again and retry."));
			require(!output.url, RecordingSettings::urlHelp());
		}
		require(!record || !sending, loc("AIの回答を待っています。回答が届いてから録画してください。",
						 "Wait for the AI response before recording."));
		if (state != Idle)
			return;
		checkOutputs(record);
		const auto generation = streamStarts;
		save();
		if (record && settings->value("confirm", true).toBool()) {
			auto confirmedVersion = version;
			auto mask = config_get_uint(output.profile, output.section,
						    output.custom ? "FFAudioMixes" : "RecTracks");
			QStringList routes;
			for (int i = 1; i < MAX_CHANNELS; i++) {
				OBSSourceAutoRelease s = obs_get_output_source(i);
				if (s.Get() && !obs_source_muted(s) &&
				    (!mask || (obs_source_get_audio_mixers(s) & mask)))
					routes << nameOf(s);
			}
			QString msg = loc(
				"録画トラックとモニター音の重複にご注意ください。",
				"Check the recording tracks and monitoring settings to avoid recording audio twice.");
			if (!routes.empty())
				msg += loc("\n同時に収録される可能性がある音源\n",
					   "\nOther audio sources that may be recorded\n") +
				       routes.join("\n");

			obs_video_info vi{};
			obs_get_video_info(&vi);
			QString details =
				QString(loc("OBSの録画設定で収録します。\n保存先　%1\n形式　%2\n%3 × %4　%5 fps\nファイル名は録画完了後に表示します。\n\n",
					    "Recording with your OBS settings.\nFolder  %1\nFormat  %2\n%3 × %4  %5 fps\nThe file name will appear when recording ends.\n\n"))
					.arg(output.path(), output.format())
					.arg(vi.output_width)
					.arg(vi.output_height)
					.arg(vi.fps_den ? double(vi.fps_num) / vi.fps_den : 0);
			QMessageBox dialog(
				QMessageBox::Question, loc("録画を開始", "Start recording"),
				details +
					(loop->isChecked()
						 ? QString(loc("「録画を停止」を押すまで繰り返し録画します。\n",
							       "Recording repeats until you click Stop recording.\n"))
						 : QString()) +
					loc("「録画開始」を押した時点の画像、音声、動画を使います。\n\n",
					    "Images, audio and videos are loaded when you click Start recording.\n\n") +
					msg,
				QMessageBox::Yes | QMessageBox::Cancel, this);
			dialog.setTextFormat(Qt::PlainText);
			dialog.button(QMessageBox::Yes)->setText(loc("録画開始", "Start recording"));
			dialog.setCheckBox(
				new QCheckBox(loc("次回から確認を省略する", "Skip this confirmation next time")));
			if (dialog.exec() != QMessageBox::Yes)
				return;
			if (dialog.checkBox()->isChecked())
				settings->setValue("confirm", false);
			save();
			require(!sending && confirmedVersion == version,
				loc("スクリプトが更新されました。録画をやり直してください。",
				    "The script changed. Please start recording again."));
		}
		require(generation == streamStarts,
			loc("操作中に配信が始まりました。配信画面を確認し、演出を流すときに「再生」を押してください。",
			    "Streaming started. Check your live output and click Play when ready."));
		checkOutputs(record);
		releaseScreen();
		auto p = std::make_unique<Player>();
		p->compile(root, data, saved);
		prepareVideos(p->media, root, p->timeline);
		p->prepare(selected);
		if (loop->isChecked())
			p->period = std::max<int64_t>(1, llround(p->timeline.end * rate));
		livePlayback = !record && obs_frontend_streaming_active();
		recordAfterPrepare = record;
		firstFrame = true;
		player = std::move(p);
		reason.clear();
		state = Preparing;
		busy(true);
		if (!record && !livePlayback && player->track.src.Get())
			obs_source_set_monitoring_enabled(player->track.src, true);
		// Wait for the first source update and the following rendered frame.
		lastFrame = obs_get_video_frame_time();
		framesToPrepare = 2;
		clock.start();
		tick.start();
		message(loc("描画を準備しています", "Preparing video"));
	}
	void prepared()
	{
		checkOutputs(recordAfterPrepare);
		if (recordAfterPrepare)
			require(!RecordingSettings{}.url, RecordingSettings::urlHelp());
		clock.restart();
		state = recordAfterPrepare ? Waiting : Playing;
		if (recordAfterPrepare) {
			message(loc("録画開始を待っています", "Waiting for OBS to start recording"));
			accepted = false;
			requesting = true;
			obs_frontend_recording_start();
			requesting = false;
			if (state == Waiting && !accepted)
				finish(loc("OBSで録画開始に失敗しました。「設定」→「出力」で録画先とエンコーダーを確認してください。",
					   "OBS could not start recording. Check the folder and encoder under Settings → Output."),
				       true);
		} else
			message(loc("再生中", "Playing"));
	}
	void step()
	{
		double t = clock.elapsed() / 1000.;
		if (state == Preparing) {
			if (t > 10) {
				finish(loc("描画の準備がタイムアウトしました。OBSのプレビューが更新される状態に戻してから、もう一度操作してください。",
					   "Video preparation timed out. Make sure the OBS preview is updating and try again."),
				       true);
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
				finish(loc("OBSから録画開始の通知が届きません。録画中の場合はOBSで録画を停止し、出力設定を確認してください。",
					   "OBS did not confirm recording started. If OBS is recording, stop it and check the output settings."),
				       true);
			return;
		}
		if (state != Playing)
			return;
		if (owned && !obs_frontend_recording_active()) {
			state = Stopping;
			return;
		}
		// OBS may keep the UI thread busy after RECORDING_STARTED.
		// Start both timelines on the first actual playback tick.
		if (firstFrame) {
			firstFrame = false;
			clock.restart();
			t = 0;
		}
		t = player->step(t);
		if (!player->period && t >= player->timeline.end + 0.10) {
			halt(loc("完了", "Finished"), true);
			return;
		}
		progress->setValue(int(std::min(1000., t * 1000 / player->timeline.end)));
		status->setText(QString("%1　%2 / %3")
					.arg(owned ? loc("録画中", "Recording") : loc("再生中", "Playing"),
					     durationText(t), durationText(player->timeline.end)));
	}
	static void eventCallback(obs_frontend_event e, void *arg)
	{
		auto self = static_cast<Dock *>(arg);
		if (e == OBS_FRONTEND_EVENT_FINISHED_LOADING) {
			auto last = self->settings->value("last").toString();
			if (!last.isEmpty() && QFileInfo::exists(last + "/main.js"))
				self->ui([&] { self->project(last); });
		}
		if (e == OBS_FRONTEND_EVENT_EXIT || e == OBS_FRONTEND_EVENT_SCRIPTING_SHUTDOWN ||
		    e == OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGING) {
			self->ui([self] { self->savePrompt(); });
			if (self->dirty && !self->syncing) {
				try {
					self->sync(true, true);
				} catch (const std::exception &) {
					blog(LOG_WARNING,
					     "Broadcascript: saving main.js failed, keeping a local draft");
				}
				if (self->dirty) {
					try {
						self->protectDraft(self->editor->toPlainText().toUtf8());
					} catch (const std::exception &ex) {
						blog(LOG_ERROR, "Broadcascript: %s", ex.what());
					}
				}
			}
			self->releaseScreen();
			self->normalEnd = false;
			if (self->state != Idle)
				self->finish(loc("終了", "Ended"));
			return;
		}
		if (e == OBS_FRONTEND_EVENT_STREAMING_STARTING) {
			++self->streamStarts;
			if (self->state == Preparing && self->recordAfterPrepare)
				self->finish(
					loc("配信開始のため録画を中止しました。録画にはOBSの「録画開始」を使ってください。",
					    "Streaming started. Use Start Recording in OBS."),
					true);
			if (self->player && !self->recordAfterPrepare) {
				self->livePlayback = true;
				if (self->player->track.src.Get())
					obs_source_set_monitoring_enabled(self->player->track.src, false);
			}
		}
		if (e == OBS_FRONTEND_EVENT_STREAMING_STARTED || e == OBS_FRONTEND_EVENT_STREAMING_STOPPED ||
		    e == OBS_FRONTEND_EVENT_RECORDING_STARTED || e == OBS_FRONTEND_EVENT_RECORDING_STOPPED)
			self->updateRecordButton();
		if (self->held && (e == OBS_FRONTEND_EVENT_STREAMING_STOPPED ||
				   e == OBS_FRONTEND_EVENT_RECORDING_STOPPED) &&
		    !obs_frontend_streaming_active() && !obs_frontend_recording_active())
			self->releaseScreen();
		// A live performance never owns OBS's manual or automatic recording.
		if (self->livePlayback)
			return;
		if (e == OBS_FRONTEND_EVENT_RECORDING_STARTING) {
			if (self->state == Waiting) {
				if (self->requesting)
					self->accepted = true;
				else
					self->finish(loc("外部で録画が開始されました",
							 "Recording started outside Broadcascript"));
			} else if (self->state == Playing || self->state == Preparing)
				self->finish(
					loc("外部で録画が開始されました", "Recording started outside Broadcascript"));
		}
		if (e == OBS_FRONTEND_EVENT_RECORDING_STARTED && self->state == Waiting && self->accepted) {
			self->owned = true;
			self->resultCode = -1;
			self->recording = obs_frontend_get_recording_output();
			if (self->recording.Get())
				signal_handler_connect(obs_output_get_signal_handler(self->recording), "stop", onStop,
						       self);
			self->state = Playing;
			self->clock.restart();
			if (!self->reason.isEmpty())
				self->halt(self->reason);
		} else if (e == OBS_FRONTEND_EVENT_RECORDING_STOPPING && self->owned) {
			if (self->state == Playing && !self->firstFrame)
				self->normalEnd = true;
			self->owned = false;
			self->state = Stopping;
		} else if (e == OBS_FRONTEND_EVENT_RECORDING_STOPPED && self->state != Idle) {
			auto time = self->clock.elapsed() / 1000.;
			bool tracked = self->recording.Get() != nullptr;
			auto raw = tracked ? obs_frontend_get_last_recording() : nullptr;
			auto path = QString::fromUtf8(raw);
			bfree(raw);
			if (!tracked) {
				self->finish(loc("録画停止", "Recording stopped"));
				return;
			}
			// FFmpeg can notify the frontend from inside the stop signal, before onStop runs.
			self->state = Stopping;
			QTimer::singleShot(0, self, [self, path, time] {
				if (self->state != Stopping || !self->recording.Get())
					return;
				self->finish(self->reason.isEmpty() ? loc("録画停止", "Recording stopped")
								    : self->reason);
				if (self->firstFrame)
					self->error(loc(
						"スクリプトの再生前に録画を停止したため、演出を収録できませんでした。"
						"録画ファイルが残っていても再生できない場合があります。もう一度「録画」を押し、演出が始まるまでお待ちください。",
						"Recording stopped before playback began. The file may be unplayable. Click Record again and wait for playback to start."));
				else if (self->resultCode.load() == OBS_OUTPUT_SUCCESS)
					self->completion(path, time);
				else
					self->error(loc(
						"OBSから録画の正常終了を確認できません。保存先の空き容量と録画ファイルを確認し、"
						"OBSの「ヘルプ」→「ログファイル」でエラーを確認してください。",
						"OBS did not confirm that recording finished correctly. Check the file, free disk space and Help → Log Files in OBS."));
			});
		} else if (e == OBS_FRONTEND_EVENT_RECORDING_PAUSED && self->owned)
			self->halt(loc("録画が一時停止されました", "Recording paused"));
	}
	template<class F> void guard(F f)
	{
		try {
			f();
		} catch (const std::exception &ex) {
			auto msg = QString::fromUtf8(ex.what());
			bool script = dynamic_cast<const ScriptError *>(&ex) != nullptr;
			if (script)
				msg.prepend(loc(
					"スクリプトを実行できません。以下の内容を確認し、スクリプトを修正して再生してください。\n\n",
					"Cannot run the script. Fix the issue below, then click Play.\n\n"));
			if (state != Idle)
				halt(msg);
			else {
				message(loc("開始できません", "Could not start"));
				startFailed = true;
			}
			error(msg, script);
		}
	}

	void buildMenu()
	{
		menu->clear();
		menu->addAction(loc("新しいプロジェクトを作る", "New project"), this,
				[this] { ui([this] { makeProject(); }); });
		menu->addAction(loc("プロジェクトを開く", "Open project"), this, [this] { ui([this] { open(); }); });
		menu->addSection(loc("最近開いたプロジェクト", "Recent projects"));
		for (auto recent : settings->value("recent").toStringList()) {
			auto a = menu->addAction(QFileInfo(recent).fileName(), this,
						 [this, recent] { ui([this, recent] { project(recent); }); });
			a->setToolTip(recent);
			a->setEnabled(recent != root);
		}
		menu->addSeparator();
		menu->addAction(loc("プロジェクトフォルダーを開く", "Open project folder"), this,
				[this] { QDesktopServices::openUrl(QUrl::fromLocalFile(root)); });
		menu->addAction(loc("プロジェクトを閉じる", "Close project"), this, [this] {
			ui([this] {
				save();
				savePrompt();
				settings->remove("last");
				releaseScreen();
				root.clear();
				loadText({});
				resetChat();
				prompt->clear();
				folder->clear();
				pages->setCurrentIndex(0);
				projects->hide();
			});
		});
	}
	void buildTabs(QVBoxLayout *col)
	{
		auto pane = [&](QString title) {
			auto widget = new QWidget;
			auto box = new QVBoxLayout(widget);
			box->setContentsMargins(6, 8, 6, 4);
			tabs->addTab(widget, title);
			return box;
		};
		auto button = [&](QLayout *box, QString title, QString name, std::function<void()> cb) {
			auto b = action(box, title, name);
			connect(b, &QPushButton::clicked, this, [this, cb] { ui(cb); });
			return b;
		};
		auto ai = pane(loc("AIチャット", "AI Chat"));
		ai->addWidget(intro);
		auto initial = new QVBoxLayout(intro);
		initial->setContentsMargins(0, 0, 0, 0);
		auto welcome = new QLabel(loc("素材を追加し、作りたい映像を伝えましょう。",
					      "Add assets and describe the video you want."));
		welcome->setWordWrap(true);
		initial->addWidget(welcome);
		auto row = new QHBoxLayout;
		initial->addLayout(row);
		actions << button(row, loc("OBSから選択", "Choose from OBS"), "addOBS", [this] { choose(); });
		button(row, loc("ファイルを追加", "Add files"), "addMedia", [this] { pick(); });
		auto examples = new QComboBox;
		examples->addItems({loc("依頼例を選ぶ", "Choose a prompt"),
				    loc("画像をゆっくり拡大して", "Slowly zoom in on the image"),
				    loc("音声に合わせて字幕を出して", "Time the captions to the audio"),
				    loc("シーンを順番に切り替えて", "Switch scenes in sequence")});
		initial->addWidget(examples);
		connect(examples, &QComboBox::textActivated, this, [this, examples](QString s) {
			if (examples->currentIndex() > 0)
				appendPrompt(s);
		});
		ai->addWidget(chat, 1);
		chat->setOpenLinks(false);
		chat->setObjectName("conversation");
		auto scroll = chat->verticalScrollBar();
		connect(scroll, &QScrollBar::valueChanged, this,
			[this, scroll](int value) { followChat = value == scroll->maximum(); });
		connect(scroll, &QScrollBar::rangeChanged, this, [this, scroll](int, int last) {
			if (followChat)
				scroll->setValue(last);
		});
		waiting->setObjectName("waiting");
		waiting->setWordWrap(true);
		waiting->hide();
		ai->addWidget(waiting);
		setup = button(ai, loc("AIを設定する", "Set up AI"), "setupAI", [this] {
			if (keyDialog(this, keyFile))
				updateKey();
		});
		prompt->setToolTip(loc("Enter / Shift+Enter で改行、Ctrl+Enter で送信",
				       "Enter or Shift+Enter for a new line, Ctrl+Enter to send"));
		prompt->setMaximumHeight(95);
		ai->addWidget(prompt);
		send = action(ai, loc("送信  Ctrl+Enter", "Send  Ctrl+Enter"), "send");
		prompt->submit = [this] {
			send->click();
		};
		draftSave.setSingleShot(true);
		connect(&draftSave, &QTimer::timeout, this, [this] { ui([this] { savePrompt(); }); });
		connect(prompt, &QPlainTextEdit::textChanged, this, [this] {
			updateKey();
			promptDirty = true;
			draftSave.start(350);
		});
		connect(send, &QPushButton::clicked, this, [this] {
			try {
				startRequest();
			} catch (const std::exception &ex) {
				post(QString::fromUtf8(ex.what()));
			}
		});
		updateKey();
		answer.setInterval(150);
		connect(&answer, &QTimer::timeout, this, [this] { checkAnswer(); });
		auto script = pane(loc("スクリプト", "Script"));
		auto info = new QHBoxLayout;
		script->addLayout(info);
		info->addWidget(new QLabel("main.js"));
		info->addStretch();
		info->addWidget(fileState);
		editor->setObjectName("mainJS");
		editor->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
		editor->setLineWrapMode(QPlainTextEdit::NoWrap);
		editor->setTabStopDistance(QFontMetricsF(editor->font()).horizontalAdvance(' ') * 4);
		script->addWidget(editor);
		connect(editor, &QPlainTextEdit::textChanged, this, [this] {
			if (root.isEmpty())
				return;
			editor->resetCheck();
			++version;
			dirty = true;
			fileState->setText(blocked ? loc("競合中・退避待ち", "Conflict · Backup pending")
						   : loc("保存待ち", "Saving"));
			autosave.start();
		});
		editor->setup(data + "/../broadcascript-js.exe");
		script->addWidget(editor->diagnostic);
		autosave.setSingleShot(true);
		autosave.setInterval(400);
		connect(&autosave, &QTimer::timeout, this, [this] {
			try {
				if (blocked) {
					protectDraft(editor->toPlainText().toUtf8());
					fileState->setText(loc("競合中・退避済み", "Conflict · Backed up"));
				} else
					sync(true);
			} catch (const std::exception &e) {
				fileState->setText(loc("保存失敗", "Save failed"));
				error(QString::fromUtf8(e.what()));
			}
		});
		auto files = pane(loc("素材", "Assets"));
		files->addWidget(new QLabel(loc("OBSソース", "OBS sources")));
		actions << button(files, loc("＋ OBSから選択", "+ Choose from OBS"), "selectSources",
				  [this] { choose(); });
		files->addWidget(sources, 1);
		selectionHint->setWordWrap(true);
		files->addWidget(selectionHint);
		files->addWidget(new QLabel(
			loc("ファイル   ·   この下の一覧にドロップ", "Files · Drop files into the list below")));
		button(files, loc("＋ ファイルを追加", "+ Add files"), "pick", [this] { pick(); });
		files->addWidget(assets, 2);
		assets->addPaths = [this](QStringList paths) {
			ui([&] { addFiles(paths); });
		};
		files->addWidget(new QLabel(
			loc("ダブルクリックでスクリプト用のパスをコピー", "Double-click to copy the script path")));
		for (QListWidget *list : {sources, static_cast<QListWidget *>(assets)}) {
			connect(list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *it) {
				QApplication::clipboard()->setText(it->data(Qt::UserRole).toString());
				message(loc("コピーしました", "Copied"));
			});
		}
		col->addWidget(tabs, 1);
		status->setObjectName("status");
		status->setTextFormat(Qt::PlainText);
		status->setWordWrap(true);
		col->addWidget(status);
		progress->setRange(0, 1000);
		progress->setValue(0);
		progress->setTextVisible(false);
		progress->setMaximumHeight(5);
		col->addWidget(progress);
		live->setObjectName("live");
		live->setWordWrap(true);
		col->addWidget(live);
		loop->setObjectName("loop");
		hold->setObjectName("hold");
		auto updateHoldText = [this](bool repeat) {
			hold->setText(repeat ? loc("停止時の画面を維持する", "Keep screen on stop")
					     : loc("再生終了・停止時の画面を維持する", "Keep screen on finish or stop"));
		};
		updateHoldText(false);
		connect(loop, &QCheckBox::toggled, this, updateHoldText);
		loop->setToolTip(loc("再生も録画も「停止」を押すまで繰り返します。",
				     "Play and Record repeat the script until you click Stop."));
		hold->setToolTip(loc("演出の音を止め、表示中の画面を残します。「元のシーンと配置に戻す」でいつでも戻せます。",
				     "Stop the script audio and keep what's visible. Click Restore scene and layout to return."));
		for (auto option : {loop, hold}) {
			col->addWidget(option);
			connect(option, &QCheckBox::clicked, this, [this, option](bool checked) {
				settings->setValue(selectionKey() + "/" + option->objectName(), checked);
			});
		}
		holding->setWordWrap(true);
		col->addWidget(holding);
		restoreNow = button(col, loc("↶ 元のシーンと配置に戻す", "↶ Restore scene and layout"),
				    "restoreNow", [this] { releaseScreen(); });
		restoreNow->setProperty("class", "button-primary");
		restoreNow->setMinimumHeight(40);
		restoreNow->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
		showHold(false);
		row = new QHBoxLayout;
		col->addLayout(row);
		actions << button(row, loc("▶ 再生", "▶ Play"), "play", [this] { guard([this] { start(false); }); });
		stop = button(row, loc("■ 停止", "■ Stop"), "stop",
			      [this] { halt(loc("停止しました", "Stopped"), true); });
		recordButton =
			button(row, loc("● 録画", "● Record"), "record", [this] { guard([this] { start(true); }); });
		busy(false);
	}

public:
	Dock()
	{
		data = QDir::cleanPath(QString::fromUtf8(obs_get_module_data_path(obs_current_module())));
		char *path = obs_module_config_path("");
		config = QDir::cleanPath(QString::fromUtf8(path));
		bfree(path);
		QDir().mkpath(config);
		settings = std::make_unique<QSettings>(config + "/settings.ini", QSettings::IniFormat);
		keyFile = config + "/openai.dpapi";
		setObjectName("BroadcascriptEditor");
		auto col = new QVBoxLayout(this);
		col->setContentsMargins(8, 8, 8, 8);
		auto header = new QHBoxLayout;
		col->addLayout(header);
		projects->setMenu(menu);
		menu->setToolTipsVisible(true);
		header->addWidget(projects, 1);
		projects->hide();
		actions << projects;
		connect(menu, &QMenu::aboutToShow, this, [this] { buildMenu(); });
		connect(action(header, loc("設定", "Settings"), "settings"), &QPushButton::clicked, this,
			[this] { preferences(); });
		auto help = [this] {
			ui([this] { showHelp(this, data); });
		};
		connect(action(header, "?", "help"), &QPushButton::clicked, this, help);
		col->addWidget(pages);
		auto welcome = new QWidget;
		auto first = new QVBoxLayout(welcome);
		pages->addWidget(welcome);
		first->addStretch();
		auto icon = new QLabel;
		icon->setAlignment(Qt::AlignCenter);
		icon->setPixmap(QIcon(data + "/icon.svg").pixmap(64, 64));
		first->addWidget(icon);
		auto brand = new QLabel(loc("<h2>Broadcascript</h2>OBSで映像と音声を演出して録画します。",
					    "<h2>Broadcascript</h2>Script and record video and audio in OBS."));
		brand->setAlignment(Qt::AlignCenter);
		brand->setWordWrap(true);
		first->addWidget(brand);
		connect(action(first, loc("＋ 新しいプロジェクトを作る", "+ New project"), "newProject"),
			&QPushButton::clicked, this, [this] { ui([this] { makeProject(); }); });
		connect(action(first, loc("プロジェクトを開く", "Open project"), "open"), &QPushButton::clicked, this,
			[this] { ui([this] { open(); }); });
		folder->setObjectName("projectPath");
		folder->setPlaceholderText(
			loc("プロジェクトのパスを貼り付けて Enter", "Paste a project path and press Enter"));
		first->addWidget(folder);
		connect(folder, &QLineEdit::returnPressed, this,
			[this] { ui([this] { project(folder->text().trimmed()); }); });
		connect(action(first, loc("使い方を見る", "Open help")), &QPushButton::clicked, this, help);
		first->addStretch();
		auto workspace = new QWidget;
		pages->addWidget(workspace);
		auto layout = new QVBoxLayout(workspace);
		layout->setContentsMargins(0, 0, 0, 0);
		buildTabs(layout);
		tick.setInterval(8);
		tick.setTimerType(Qt::PreciseTimer);
		connect(&tick, &QTimer::timeout, this, [this] { guard([this] { step(); }); });
		connect(&poll, &QTimer::timeout, this, [this] {
			updateRecordButton();
			try {
				sync();
			} catch (const std::exception &e) {
				fileState->setText(loc("同期失敗", "Sync failed"));
				fileState->setToolTip(QString::fromUtf8(e.what()));
			}
		});
		poll.start(800);
		scanLater.setSingleShot(true);
		scanLater.setInterval(350);
		auto schedule = [this] {
			scanLater.start();
		};
		connect(&watcher, &QFileSystemWatcher::fileChanged, this, schedule);
		connect(&watcher, &QFileSystemWatcher::directoryChanged, this, schedule);
		connect(&scanLater, &QTimer::timeout, this, [this] {
			if (state != Idle)
				return;
			try {
				refresh();
			} catch (const std::exception &e) {
				message(QString::fromUtf8(e.what()));
			}
		});
		obs_frontend_add_save_callback(layoutCallback, this);
		obs_frontend_add_event_callback(eventCallback, this);
	}
	~Dock()
	{
		detach();
		obs_frontend_remove_event_callback(eventCallback, this);
		obs_frontend_remove_save_callback(layoutCallback, this);
	}
};
} // namespace bc
bool obs_module_load(void)
{
	bc::japanese = QString::fromUtf8(obs_get_locale()).startsWith("ja", Qt::CaseInsensitive);
	bc::registerTrack();
	bc::registerCaptions();
	auto dock = new bc::Dock;
	if (obs_frontend_add_dock_by_id("broadcascript", "Broadcascript", dock))
		return true;
	delete dock;
	return false;
}
