// Test-only OBS module. Never installed with Broadcascript.
#include <obs-module.h>
#include <obs.hpp>
#include <obs-frontend-api.h>
#include <QtWidgets/QtWidgets>
#include "assistant.hpp"
#include <windows.h>
OBS_DECLARE_MODULE()
using bc::loc;
static void offlineAI(const QString &root)
{
	try {
		auto key = QUuid::createUuid().toByteArray();
		auto encrypted = bc::protectLocalData(key, true);
		bool ok = key != encrypted && bc::protectLocalData(encrypted, false) == key;
		encrypted[0] ^= 1;
		try {
			bc::protectLocalData(encrypted, false);
			ok = false;
		} catch (const std::exception &) {
		}
		bc::Media media;
		media.scan(root, false);
		bc::references(media, root);
		auto raw = bc::compose(root, {{"files", media.list}}, "wait(1)", "test", "", "");
		auto request = QJsonDocument::fromJson(raw).object();
		auto input = request["input"].toArray().first().toObject()["content"].toArray();
		int images = 0;
		for (auto part : input)
			if (part.toObject()["type"] == "input_image") {
				auto url = part.toObject()["image_url"].toString();
				ok = ok && url.startsWith("data:image/png;base64,");
				++images;
			}
		ok = ok && images == 2 && raw.contains("test-transcript") && raw.contains("audio/a.wav") &&
		     !raw.contains(key) && !raw.contains(root.toUtf8()) && !raw.contains("data:audio") &&
		     !raw.contains("data:video");
		auto draft = bc::responseDraft(
			R"json({"status":"completed","output":[{"type":"message","content":[{"type":"output_text","text":"{\"message\":\"ok\",\"script\":\"wait(2)\"}"}]}]})json");
		ok = ok && draft.value("script") == "wait(2)";
		try {
			bc::responseDraft(R"({"status":"incomplete"})");
			ok = false;
		} catch (const std::exception &) {
		}
		blog(LOG_INFO, "BC TEST offline AI %s images=%d", ok ? "PASS" : "FAIL", images);
	} catch (const std::exception &e) {
		blog(LOG_ERROR, "BC TEST offline AI FAIL %s", e.what());
	}
}
static QString dismissError()
{
	for (auto widget : QApplication::topLevelWidgets()) {
		auto box = qobject_cast<QMessageBox *>(widget);
		if (box && box->isVisible() && box->windowTitle() != loc("録画完了", "Recording complete") &&
		    box->windowTitle() != loc("録画を開始", "Start recording")) {
			auto message = box->text() + box->informativeText() + box->detailedText();
			box->close();
			return message;
		}
	}
	return {};
}
static void selectSources(QWidget *dock, Qt::CheckState state)
{
	QTimer::singleShot(0, dock, [state] {
		auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		if (!dialog)
			return;
		if (auto tree = dialog->findChild<QTreeWidget *>()) {
			for (QTreeWidgetItemIterator it(tree); *it; ++it)
				if ((*it)->parent())
					(*it)->setCheckState(0, state);
			dialog->accept();
		} else
			dialog->reject();
	});
	dock->findChild<QPushButton *>("selectSources")->click();
}
static QByteArray readBytes(QString path)
{
	QFile file(path);
	return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
}
static void checkChat(QWidget *win, QWidget *dock, QPlainTextEdit *editor, const QString &root)
{
	auto input = dock->findChild<QPlainTextEdit *>("prompt");
	auto send = dock->findChild<QPushButton *>("send");
	auto rec = dock->findChild<QPushButton *>("record");
	auto play = dock->findChild<QPushButton *>("play");
	auto stop = dock->findChild<QPushButton *>("stop");
	auto chat = dock->findChild<QTextBrowser *>("conversation");
	auto wait = dock->findChild<QLabel *>("waiting");
	auto key = [input](Qt::KeyboardModifiers mod) {
		QKeyEvent e(QEvent::KeyPress, Qt::Key_Return, mod);
		QApplication::sendEvent(input, &e);
	};
	auto file = root + "/main.js";
	QInputMethodEvent ime("にほん", {});
	QApplication::sendEvent(input, &ime);
	bool ok = input->placeholderText().isEmpty() && !send->isEnabled();
	key(Qt::NoModifier);
	QInputMethodEvent commit;
	commit.setCommitString("日本語");
	QApplication::sendEvent(input, &commit);
	ok = ok && input->toPlainText() == "日本語" && !input->placeholderText().isEmpty();
	key(Qt::NoModifier);
	key(Qt::ShiftModifier);
	ok = ok && input->toPlainText() == "日本語\n\n";
	input->insertPlainText("画像を2秒表示して");
	key(Qt::ControlModifier);
	auto initial = wait->text();
	input->setPlainText("下書き");
	key(Qt::ControlModifier);
	ok = ok && !wait->isHidden() && !rec->isEnabled() && play->isEnabled() && !send->isEnabled();
	play->click();
	auto timer = new QTimer(win);
	QObject::connect(
		timer, &QTimer::timeout, win,
		[=, phase = 0, ticks = 0, animated = false, lock = INVALID_HANDLE_VALUE]() mutable {
			if (++ticks > 190) {
				timer->stop();
				blog(LOG_ERROR, "BC TEST chat timeout");
				win->close();
				return;
			}
			if (!wait->isHidden()) {
				animated |= wait->text() != initial;
				return;
			}
			auto transcript = chat->toPlainText();
			auto saved = readBytes(file);
			bool pass = true;
			switch (phase) {
			case 0:
				pass = ok && animated && input->toPlainText() == "下書き" && stop->isEnabled() &&
				       saved.endsWith("wait(2);") &&
				       transcript.contains(loc("更新しました", "Script updated"));
				blog(LOG_INFO, "BC TEST input=%d animated=%d retained=%d playing=%d saved=%d notice=%d",
				     ok, animated, input->toPlainText() == "下書き", stop->isEnabled(),
				     saved.endsWith("wait(2);"),
				     transcript.contains(loc("更新しました", "Script updated")));
				stop->click();
				chat->grab().save(root + "/chat.png");
				input->setPlainText("edit");
				send->click();
				editor->appendPlainText("// manual");
				break;
			case 1:
				pass = saved.endsWith("// manual") &&
				       transcript.contains(loc("依頼後の編集", "Your edits after sending"));
				input->setPlainText("edit");
				send->click();
				{
					QSaveFile f(file);
					pass = pass && f.open(QIODevice::WriteOnly) && f.write("// external") > 0 &&
					       f.commit();
				}
				break;
			case 2:
				pass = saved == "// external";
				input->setPlainText("question");
				send->click();
				break;
			case 3:
				pass = transcript.contains(loc("開始時刻", "start time")) && saved == "// external";
				input->setPlainText("empty");
				send->click();
				break;
			case 4:
				pass = transcript.contains(loc("回答が空", "response was empty"));
				input->setPlainText("fail");
				send->click();
				break;
			case 5:
				pass = transcript.contains("Mock failure") &&
				       transcript.count(loc("更新しました", "Script updated")) == 1 && rec->isEnabled();
				lock = CreateFileW(file.toStdWString().c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
						   OPEN_EXISTING, 0, nullptr);
				pass = pass && lock != INVALID_HANDLE_VALUE;
				input->setPlainText("edit");
				send->click();
				break;
			case 6:
				if (lock != INVALID_HANDLE_VALUE)
					CloseHandle(lock);
				pass = saved == "// external" && editor->toPlainText() == "// external" &&
				       transcript.contains(loc("保存できません", "could not be saved")) &&
				       transcript.count(loc("更新しました", "Script updated")) == 1;
				input->setPlainText("edit");
				send->click();
				break;
			case 7:
				pass = saved.contains("captionStyle(") &&
				       transcript.count(loc("更新しました", "Script updated")) == 2 &&
				       editor->toPlainText().toUtf8() == saved &&
				       chat->horizontalScrollBar()->maximum() == 0;
				{
					QDir().mkpath(root + "/texts");
					QFile oversized(root + "/texts/blocked.txt");
					pass &= oversized.open(QIODevice::WriteOnly | QIODevice::NewOnly) &&
						oversized.resize(bc::capacity);
					oversized.close();
					if (!pass) {
						timer->stop();
						blog(LOG_ERROR, "BC TEST chat fixture FAIL");
						win->close();
						return;
					}
					input->setPlainText("blocked-request");
					send->click();
				}
				break;
			case 8:
				pass = input->toPlainText() == "blocked-request" && transcript.contains("2 MiB");
				pass &= QFile::remove(root + "/texts/blocked.txt");
				input->setPlainText("question");
				send->click();
				break;
			case 9:
				pass = transcript.count(loc("開始時刻", "start time")) == 2 &&
				       input->toPlainText().isEmpty();
				timer->stop();
				blog(LOG_INFO, "BC TEST chat %s", ok && pass ? "PASS" : "FAIL");
				if (ok && pass)
					rec->click();
				else
					win->close();
				return;
			}
			if (!pass)
				blog(LOG_ERROR, "BC TEST chat phase %d FAIL", phase);
			ok = ok && pass;
			++phase;
		});
	timer->start(100);
}
static void run(obs_frontend_event e, void *)
{
	if (e == OBS_FRONTEND_EVENT_RECORDING_STARTED && qEnvironmentVariable("BROADCA_CASE") == "early" &&
	    !qEnvironmentVariableIsEmpty("BROADCA_TEST") &&
	    QFile::exists(QCoreApplication::applicationDirPath() + "/../../portable_mode.txt")) {
		auto win = static_cast<QWidget *>(obs_frontend_get_main_window());
		auto dock = win->findChild<QWidget *>("BroadcascriptEditor");
		dock->findChild<QPushButton *>("stop")->click();
	}
	if (e == OBS_FRONTEND_EVENT_RECORDING_STARTED && qEnvironmentVariable("BROADCA_CASE") == "delayed" &&
	    QFile::exists(QCoreApplication::applicationDirPath() + "/../../portable_mode.txt")) {
		// Simulate a busy UI thread before the first playback timer event.
		QThread::msleep(1200);
		blog(LOG_INFO, "BC TEST delayed recording start");
	}
	if (e != OBS_FRONTEND_EVENT_FINISHED_LOADING)
		return;
	auto root = QDir::fromNativeSeparators(qEnvironmentVariable("BROADCA_TEST"));
	if (root.isEmpty() || !QFile::exists(QCoreApplication::applicationDirPath() + "/../../portable_mode.txt"))
		return;
	auto win = static_cast<QWidget *>(obs_frontend_get_main_window());
	auto locale = QString::fromUtf8(obs_get_locale());
	auto expected = qEnvironmentVariable("BROADCA_LANGUAGE");
	if (!expected.isEmpty() && locale != expected) {
		blog(LOG_ERROR, "BC TEST locale FAIL");
		QTimer::singleShot(0, win, &QWidget::close);
		return;
	}
	bc::japanese = locale.startsWith("ja", Qt::CaseInsensitive);
	QTimer::singleShot(1800, win, [root, win] {
		auto dock = win->findChild<QWidget *>("BroadcascriptEditor");
		if (!dock) {
			blog(LOG_ERROR, "BC TEST missing dock");
			return;
		}
		auto test = qEnvironmentVariable("BROADCA_CASE");
		if (dock->findChild<QTabWidget *>()->tabText(0) != loc("AIチャット", "AI Chat")) {
			blog(LOG_ERROR, "BC TEST dock language FAIL");
			win->close();
			return;
		}
		auto text = dock->findChild<QPlainTextEdit *>("mainJS");
		if (test.startsWith("recover")) {
			auto dialog = dock->findChild<QDialog *>("conflict");
			auto file = root + "/main.js";
			auto disk = readBytes(file);
			auto ours = text->toPlainText();
			bool ok = dialog && dialog->isVisible() && disk.endsWith("// external change") &&
				  ours.endsWith("// local change");
			if (test == "recover-large")
				ok &= ours.size() > qsizetype(bc::capacity);
			if (test == "recover-editor")
				ok &= ours.contains("// edited again");
			if (dialog)
				dialog->findChild<QPushButton *>(test == "recover"          ? "cancel"
								 : test == "recover-editor" ? "useEditor"
											    : "useDisk")
					->click();
			QTimer::singleShot(50, win, [=] {
				if (test != "recover") {
					auto expected = test == "recover-editor" ? ours.toUtf8() : disk;
					bool pass = ok && readBytes(file) == expected &&
						    text->toPlainText().toUtf8() == expected;
					blog(LOG_INFO, "BC TEST recovery %s", pass ? "PASS" : "FAIL");
					win->close();
					return;
				}
				text->appendPlainText("// edited again\n// local change");
				QTimer::singleShot(950, win, [=] {
					auto compared = std::make_shared<bool>(false);
					QTimer::singleShot(0, win, [compared, dock] {
						if (auto box = dock->findChild<QDialog *>("conflict")) {
							*compared = true;
							box->reject();
						}
					});
					dock->findChild<QPushButton *>("play")->click();
					dismissError();
					blog(LOG_INFO, "BC TEST deferred %s",
					     ok && *compared && readBytes(file) == disk ? "PASS" : "FAIL");
					win->close();
				});
			});
			return;
		}
		if (!QFile::exists(root + "/main.js")) {
			QTimer::singleShot(0, dock, [root] {
				auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
				if (!dialog)
					return;
				QFileInfo info(QDir::cleanPath(root));
				dialog->findChild<QLineEdit *>("projectName")->setText(info.fileName());
				dialog->findChild<QLineEdit *>("projectLocation")->setText(info.absolutePath());
				dialog->accept();
			});
			dock->findChild<QPushButton *>("newProject")->click();
			if (QFileInfo(root + "/main.js").isFile() && QDir(root + "/images").exists() &&
			    QDir(root + "/audio").exists())
				blog(LOG_INFO, "BC TEST created project");
			else
				blog(LOG_ERROR, "BC TEST create FAIL");
			QTimer::singleShot(500, win, &QWidget::close);
			return;
		}
		auto path = dock->findChild<QLineEdit *>("projectPath");
		if (!path) {
			blog(LOG_ERROR, "BC TEST missing projectPath");
			win->close();
			return;
		}
		path->setText(root);
		QMetaObject::invokeMethod(path, "returnPressed");
		if (!text ||
		    text->toPlainText() != QString::fromUtf8(readBytes(root + "/main.js")).replace("\r\n", "\n")) {
			blog(LOG_ERROR, "BC TEST project open FAIL");
			win->close();
			return;
		}
		QFile sample(root + "/sample.js");
		if (test == "disclosure") {
			bool first = false, settings = false;
			auto expected = bc::disclosure();
			QTimer::singleShot(0, dock, [&] {
				auto d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
				if (!d)
					return;
				for (auto label : d->findChildren<QLabel *>())
					if (label->text() == expected)
						first = label->isVisible() &&
							label->height() >= label->heightForWidth(label->width());
				d->reject();
			});
			dock->findChild<QPushButton *>("setupAI")->click();
			QTimer::singleShot(0, dock, [&] {
				auto d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
				if (!d)
					return;
				for (auto b : d->findChildren<QPushButton *>())
					if (b->text() == loc("AIへの送信内容について", "What is sent to OpenAI?")) {
						QTimer::singleShot(0, d, [&] {
							if (auto info = qobject_cast<QMessageBox *>(
								    QApplication::activeModalWidget())) {
								settings = info->text() == expected;
								info->accept();
							}
						});
						b->click();
					}
				d->reject();
			});
			dock->findChild<QPushButton *>("settings")->click();
			blog(LOG_INFO, "BC TEST disclosure %s first=%d settings=%d",
			     first && settings ? "PASS" : "FAIL", first, settings);
			win->close();
			return;
		}
		if (test == "url") {
			auto rec = dock->findChild<QPushButton *>("record");
			auto tip = rec->toolTip();
			QHelpEvent hover(QEvent::ToolTip, QPoint(4, 4), rec->mapToGlobal(QPoint(4, 4)));
			QApplication::sendEvent(rec, &hover);
			bool ok = !rec->isEnabled() && tip.contains("URL") &&
				  tip.contains(loc("ファイルに出力", "Output to File")) && QToolTip::text() == tip &&
				  dock->findChild<QPushButton *>("play")->isEnabled();
			rec->click();
			blog(LOG_INFO, "BC TEST url %s disabled=%d tooltip=%d", ok ? "PASS" : "FAIL", !rec->isEnabled(),
			     QToolTip::text() == tip);
			win->close();
			return;
		}
		if (test == "limits") {
			QDir(root).mkpath("texts");
			auto path = root + "/texts/unused.md";
			bc::Inventory inventory;
			bc::Media media;
			auto request = [&] {
				media.list = {};
				bc::references(media, root);
				return bc::compose(root, inventory.json(media), "wait(1)", "test", "", "");
			};
			bool ok = false;
			try {
				QByteArray content(bc::capacity - 1, 'A');
				bc::saveFile(path, content);
				auto raw = request();
				ok = raw.contains(content) && raw.contains("unused.md");
				bc::saveFile(path, content + 'B');
				request();
				ok = false;
			} catch (const std::exception &e) {
				auto msg = QString::fromUtf8(e.what());
				ok &= msg.contains("unused.md") && msg.contains("2 MiB") &&
				      msg.contains(loc("未満", "less than"));
			}
			blog(LOG_INFO, "BC TEST limits %s", ok ? "PASS" : "FAIL");
			win->close();
			return;
		}
		if (test == "offline") {
			offlineAI(root);
			win->close();
			return;
		}
		if (test == "help") {
			dock->findChild<QPushButton *>("help")->click();
			auto dialog = dock->findChild<QDialog *>("helpDialog");
			auto topics = dialog ? dialog->findChild<QListWidget *>("helpTopics") : nullptr;
			auto body = dialog ? dialog->findChild<QTextBrowser *>("helpText") : nullptr;
			bool ok = topics && body && dialog->isVisible() && topics->count() == 15 &&
				  topics->item(0)->text() == loc("はじめに・基本操作", "Getting started");
			QSet<QString> pages;
			for (int i = 0; ok && i < topics->count(); ++i) {
				topics->setCurrentRow(i);
				auto page = body->toPlainText().trimmed();
				ok = !page.isEmpty() && !pages.contains(page);
				pages.insert(page);
			}
			if (dialog)
				dialog->close();
			blog(LOG_INFO, "BC TEST help %s", ok ? "PASS" : "FAIL");
			win->close();
			return;
		}
		if (test.startsWith("conflict")) {
			auto file = root + "/main.js";
			auto external = readBytes(file) + "\n// external change";
			QString blockedPath;
			if (test == "conflict-fail") {
				auto hash = QCryptographicHash::hash(root.toUtf8(), QCryptographicHash::Sha256).toHex();
				auto path = obs_module_get_config_path(obs_get_module("broadcascript"), "");
				blockedPath = QDir(QString::fromUtf8(path)).filePath("draft-" + hash + ".js");
				bfree(path);
				if (!QDir().mkdir(blockedPath)) {
					blog(LOG_ERROR, "BC TEST conflict setup FAIL");
					win->close();
					return;
				}
			}
			if (test == "conflict-large")
				text->setPlainText(
					QString("//1234567890123456789012345678901234567890123456789012345678901234\n")
						.repeated(32000));
			text->appendPlainText("// local change");
			QSaveFile out(file);
			if (!out.open(QIODevice::WriteOnly) || out.write(external) != external.size() ||
			    !out.commit()) {
				blog(LOG_ERROR, "BC TEST conflict write FAIL");
				win->close();
				return;
			}
			auto timer = new QTimer(win);
			QObject::connect(timer, &QTimer::timeout, win, [=, ticks = 0]() mutable {
				auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
				if (!dialog || dialog->objectName() != "conflict") {
					if (++ticks < 60)
						return;
					timer->stop();
					blog(LOG_ERROR, "BC TEST conflict timeout");
					win->close();
					return;
				}
				timer->stop();
				bool kept = text->toPlainText().endsWith("// local change") &&
					    readBytes(file) == external;
				if (test == "conflict-fail") {
					bool warned = false;
					for (auto label : dialog->findChildren<QLabel *>())
						warned |= label->text().contains(
							loc("退避できません", "Could not back up"));
					kept &= QDir().rmdir(blockedPath) && warned;
				}
				bool resolve = test == "conflict" || test == "conflict-fail";
				dialog->findChild<QPushButton *>(resolve ? "useDisk" : "cancel")->click();
				QTimer::singleShot(1000, win, [=] {
					bool ok = kept &&
						  text->toPlainText().endsWith(resolve ? "// external change"
										       : "// local change") &&
						  readBytes(file) == external;
					blog(LOG_INFO, "BC TEST conflict %s", ok ? "PASS" : "FAIL");
					win->close();
				});
			});
			timer->start(100);
			return;
		}
		if (sample.open(QIODevice::ReadOnly))
			text->setPlainText(QString::fromUtf8(sample.readAll()));
		if (test == "restore" || test == "layers" || test == "selection" || test == "loop") {
			auto play = dock->findChild<QPushButton *>("play");
			auto stop = dock->findChild<QPushButton *>("stop");
			OBSSourceAutoRelease parent = obs_frontend_get_current_scene();
			auto sc = obs_scene_from_source(parent);
			OBSDataAutoRelease initial = obs_data_create();
			obs_data_set_string(initial, "text", "original");
			OBSSourceAutoRelease src = obs_source_create_private(
				obs_get_latest_input_type_id("text_gdiplus"), "Existing text", initial);
			auto it = obs_scene_add(sc, src);
			OBSSceneItem ref(it);
			vec2 pos{25.f, 40.f};
			obs_sceneitem_set_pos(it, &pos);
			selectSources(dock, Qt::Checked);
			auto inventory = root + "/scene.json";
			auto items = QJsonDocument::fromJson(readBytes(inventory)).object()["items"].toArray();
			QString key;
			for (auto entry : items)
				if (entry.toObject()["name"].toString() == "Existing text")
					key = entry.toObject()["key"].toString();
			if (key.isEmpty()) {
				blog(LOG_ERROR, "BC TEST source selection FAIL");
				win->close();
				return;
			}
			if (test == "loop") {
				auto loop = dock->findChild<QCheckBox *>("loop");
				auto hold = dock->findChild<QCheckBox *>("hold");
				auto undo = dock->findChild<QPushButton *>("restoreNow");
				bool defaults = loop && hold && undo && !loop->isChecked() && !hold->isChecked() &&
						undo->isHidden();
				if (!defaults) {
					blog(LOG_ERROR, "BC TEST loop defaults FAIL");
					win->close();
					return;
				}
				loop->click();
				text->setPlainText("const a=source('" + key +
						   "');a.moveTo(525,40,.6);image('images/card.png').show();wait(.7);");
				play->click();
				auto sample = new QTimer(win);
				QObject::connect(
					sample, &QTimer::timeout, win,
					[=, last = 25.f, wraps = 0, ticks = 0]() mutable {
						vec2 p{};
						obs_sceneitem_get_pos(ref, &p);
						if (last > 425 && p.x < 125)
							++wraps;
						last = p.x;
						if (++ticks < 100 && wraps < 2)
							return;
						sample->stop();
						bool ok = wraps == 2 && stop->isEnabled() && !loop->isEnabled() && !hold->isEnabled();
						stop->click();
						obs_sceneitem_get_pos(ref, &p);
						ok &= std::abs(p.x - 25) < .5 &&
						      !obs_scene_find_source(sc, "images/card.png");
						loop->click();
						hold->click();
						text->setPlainText("source('" + key +
								   "').position(290,10).set('end').hide();image('images/card.png').show();wait(.3);");
						play->click();
						QTimer::singleShot(950, win, [=] {
							vec2 after{};
							obs_sceneitem_get_pos(ref, &after);
							bool kept = !stop->isEnabled() && !obs_sceneitem_visible(ref) &&
								    std::abs(after.x - 290) < .5 && play->isEnabled() &&
								    !undo->isHidden() && undo->isEnabled() &&
								    obs_scene_find_source(sc, "images/card.png");
							undo->click();
							obs_sceneitem_get_pos(ref, &after);
							OBSDataAutoRelease d =
								obs_source_get_settings(obs_sceneitem_get_source(ref));
							bool restored = undo->isHidden() && obs_sceneitem_visible(ref) &&
									std::abs(after.x - 25) < .5 && std::abs(after.y - 40) < .5 &&
									!obs_scene_find_source(sc, "images/card.png") &&
									!strcmp(obs_data_get_string(d, "text"), "original");
							blog(LOG_INFO, "BC TEST loop %s", ok && kept && restored ? "PASS" : "FAIL");
							hold->click();
							obs_sceneitem_remove(ref);
							win->close();
						});
					});
				sample->start(30);
				return;
			}
			if (test == "layers") {
				auto order = obs_sceneitem_get_order_position(it);
				QString handle = "source('" + key + "')";
				QString caption = "captions('" + key + "');";
				QString sampleCode = "image('images/card.png').show();say('audio/a.wav','Test');";
				bool ok = true;
				for (bool read : {true, false}) {
					OBSDataAutoRelease cfg = obs_data_create();
					obs_data_set_bool(cfg, "read_from_file", read);
					obs_source_update(src, cfg);
					for (const QString &code :
					     {handle + ".position(4,5).hide();wait(1)", handle + ".set('abc');wait(1)",
					      caption + sampleCode}) {
						text->setPlainText(code);
						play->click();
						auto msg = dismissError();
						bool reject = read && !code.contains(".hide");
						ok &= stop->isEnabled() != reject &&
						      (reject ? msg.contains(loc("ファイルからの読み取り",
										 "Read from file")) &&
									msg.contains(code.startsWith("captions")
											     ? "captions"
											     : "set")
							      : msg.isEmpty());
						stop->click();
					}
				}
				text->setPlainText(caption + sampleCode);
				play->click();
				QTimer::singleShot(750, win, [=] {
					auto image = obs_scene_find_source(sc, "images/card.png");
					auto matches = [&](const char *value) {
						OBSDataAutoRelease d =
							obs_source_get_settings(obs_sceneitem_get_source(ref));
						return !strcmp(obs_data_get_string(d, "text"), value);
					};
					bool visible = image &&
						       obs_sceneitem_get_order_position(ref) >
							       obs_sceneitem_get_order_position(image) &&
						       matches("Test");
					stop->click();
					bool restored = matches("original") &&
							obs_sceneitem_get_order_position(ref) == order;
					text->setPlainText(sampleCode);
					play->click();
					auto cap = obs_scene_find_source(sc, "Broadcascript Captions");
					image = obs_scene_find_source(sc, "images/card.png");
					bool standard = cap && image &&
							obs_sceneitem_get_order_position(cap) >
								obs_sceneitem_get_order_position(image);
					stop->click();
					blog(LOG_INFO,
					     "BC TEST layers %s operations=%d visible=%d restored=%d standard=%d",
					     ok && visible && restored && standard ? "PASS" : "FAIL", ok, visible,
					     restored, standard);
					obs_sceneitem_remove(ref);
					win->close();
				});
				return;
			}
			if (test == "selection") {
				auto input = dock->findChild<QPlainTextEdit *>("prompt");
				auto send = dock->findChild<QPushButton *>("send");
				auto run = [=] {
					input->setPlainText("edit");
					send->click();
				};
				run();
				selectSources(dock, Qt::Checked);
				QTimer::singleShot(1500, win, [=] {
					auto saved = readBytes(root + "/main.js");
					bool same = saved.contains("Updated script");
					text->appendPlainText("// before");
					run();
					selectSources(dock, Qt::Unchecked);
					QTimer::singleShot(1500, win, [=] {
						auto chat = dock->findChild<QTextBrowser *>("conversation");
						bool kept =
							readBytes(root + "/main.js").endsWith("// before") &&
							chat->toPlainText().contains(loc("ソースの選択が変わった",
											 "source selection changed"));
						blog(LOG_INFO, "BC TEST selection %s same=%d kept=%d",
						     same && kept ? "PASS" : "FAIL", same, kept);
						obs_sceneitem_remove(ref);
						win->close();
					});
				});
				return;
			}
			text->setPlainText("const a=source('" + key + "');a.position(120,220);a.set('test');wait(4);");
			selectSources(dock, Qt::Unchecked);
			auto hidden = QJsonDocument::fromJson(readBytes(inventory)).object().value("items");
			play->click();
			bool rejected = !dismissError().isEmpty() && !stop->isEnabled() && hidden.isArray() &&
					hidden.toArray().isEmpty();
			blog(LOG_INFO, "BC TEST unselected %s", rejected ? "PASS" : "FAIL");
			if (stop->isEnabled())
				stop->click();
			selectSources(dock, Qt::Checked);
			play->click();
			QTimer::singleShot(900, win, [=] {
				auto item = ref.Get();
				auto source = obs_sceneitem_get_source(item);
				auto matches = [&](float x, const char *word) {
					vec2 actual{};
					obs_sceneitem_get_pos(item, &actual);
					OBSDataAutoRelease d = obs_source_get_settings(source);
					return std::abs(actual.x - x) < .5 &&
					       !strcmp(obs_data_get_string(d, "text"), word);
				};
				bool ok = matches(120, "test");
				stop->click();
				ok = ok && matches(25, "original");
				play->click();
				QTimer::singleShot(900, win, [=] {
					obs_sceneitem_remove(ref);
					QTimer::singleShot(300, win, [=] {
						blog(LOG_INFO, "BC TEST restore %s deletion %s", ok ? "PASS" : "FAIL",
						     dismissError().contains(loc("削除", "removed")) ? "PASS" : "FAIL");
						win->close();
					});
				});
			});
			return;
		}
		if (test == "preview") {
			auto w = dock->parentWidget();
			if (w) {
				w->show();
				w->raise();
			}
			return;
		}
		if (test == "draft") {
			auto input = dock->findChild<QPlainTextEdit *>("prompt");
			auto attempt = [&](QString code, bool offer) {
				auto before = input->toPlainText();
				text->setPlainText(code);
				dock->findChild<QPushButton *>("play")->click();
				for (auto box : dock->findChildren<QMessageBox *>()) {
					if (!box->isVisible())
						continue;
					for (auto button : box->buttons())
						if (button->text() == loc("AIに修正を依頼", "Ask AI to fix")) {
							button->click();
							return offer &&
							       input->toPlainText().startsWith(
								       (before.isEmpty() ? QString()
											 : before + "\n\n") +
								       loc("このエラー", "Please fix this error")) &&
							       dock->findChild<QLabel *>("waiting")->isHidden();
						}
					box->close();
					return !offer && input->toPlainText() == before;
				}
				return false;
			};
			bool ok = attempt("throw 'test'", true);
			ok &= attempt("say('audio/absent.wav','error')", false);
			ok &= attempt("audio('audio/a.wav').volume(2);wait(1)", true);
			input->setPlainText("編集中");
			auto examples = dock->findChild<QComboBox *>();
			input->selectAll();
			examples->setCurrentIndex(1);
			examples->textActivated(examples->currentText());
			ok &= input->toPlainText() == "編集中\n\n" + examples->currentText();
			input->undo();
			ok &= input->toPlainText() == "編集中";
			input->selectAll();
			ok &= attempt("captionStyle({size:-1});say('audio/a.wav','a')", true);
			input->undo();
			ok &= input->toPlainText() == "編集中" && attempt("source('Error').show();wait(2)", false);
			blog(LOG_INFO, "BC TEST draft %s", ok ? "PASS" : "FAIL");
			win->close();
			return;
		}
		if (test == "check") {
			auto verify = dock->findChild<QPushButton *>("play");
			auto label = dock->findChild<QLabel *>("status");
			auto reject = [&](QString code, QString match) {
				text->setPlainText(code);
				verify->click();
				return dismissError().contains(match) && verify->isEnabled();
			};
			bool ok =
				reject("source('videos/../clip.mp4').play();wait(1)", "videos") &&
				reject("source('https://example.invalid/clip.mp4').play();wait(1)",
				       loc("素材", "Asset")) &&
				reject("source('videos/clip.mp4').play(true);wait(1)", "play()") &&
				reject("captionStyle({size:-1});say('audio/a.wav','test')", loc("字幕", "Caption")) &&
				reject("captions('x');captionStyle({});say('audio/a.wav','test')",
				       loc("標準字幕", "built-in captions")) &&
				reject("image('../secret.png').show();wait(1)", loc("素材", "Asset")) &&
				reject("image('images/card.png').moveTo(1,2,3);image('images/card.png').position(1,2)",
				       loc("重複", "overlap")) &&
				reject("say('audio/not-found.wav','test')", "not-found.wav");
			const QString clip = "source('videos/clip.mp4').play();";
			OBSSourceAutoRelease scene = obs_frontend_get_current_scene();
			auto sc = obs_scene_from_source(scene);
			ok &= reject(clip + "source('missing').show();wait(1)", "missing") &&
			      !obs_scene_find_source(sc, "videos/clip.mp4");
			text->setPlainText(clip + "image('images/card.png').show();wait(3)");
			dock->findChild<QPushButton *>("play")->click();
			QTimer::singleShot(400, win, [win, dock, label, ok, root] {
				OBSSourceAutoRelease current = obs_frontend_get_current_scene();
				auto stage = obs_scene_from_source(current);
				auto item = obs_scene_find_source(stage, "videos/clip.mp4");
				OBSSource video(item ? obs_sceneitem_get_source(item) : nullptr);
				bool playing = video && obs_source_media_get_state(video) == OBS_MEDIA_STATE_PLAYING;
				OBSDataAutoRelease cfg = video ? obs_source_get_settings(video) : nullptr;
				auto path = cfg.Get() ? QString::fromUtf8(obs_data_get_string(cfg, "local_file")) : QString();
				auto original = root + "/videos/clip.mp4";
				bool copied = QFileInfo(path).isFile() && QFileInfo(path) != QFileInfo(original);
				dock->findChild<QPushButton *>("stop")->click();
				bool passed = ok && playing && copied && !obs_scene_find_source(stage, "videos/clip.mp4") &&
					      label->text().contains(loc("停止", "Stopped"));
				// OBS can retain the media source after its last scene item disappears.
				QTimer::singleShot(100, win, [video] {});
				QTimer::singleShot(500, win, [win, path, original, passed] {
					bool clean = !QFileInfo::exists(path) && QFileInfo(original).isFile();
					blog(LOG_INFO, "BC TEST validation and stop %s", passed && clean ? "PASS" : "FAIL");
					win->close();
				});
			});
			return;
		}
		if (test == "record" || test == "delayed") {
			auto elapsed = new QTimer(win);
			auto status = dock->findChild<QLabel *>("status");
			QObject::connect(elapsed, &QTimer::timeout, win, [elapsed, status] {
				if (status->text().startsWith(loc("録画中", "Recording"))) {
					blog(LOG_INFO, "BC TEST first playback tick observed");
					elapsed->stop();
				}
			});
			elapsed->start(10);
		}
		auto messages = new QTimer(win);
		QObject::connect(messages, &QTimer::timeout, win, [win, messages, test] {
			for (auto widget : QApplication::topLevelWidgets()) {
				auto box = qobject_cast<QMessageBox *>(widget);
				if (!box || !box->isVisible())
					continue;
				if (box->windowTitle() == loc("録画を開始", "Start recording")) {
					blog(LOG_INFO, "BC TEST confirmation %s", box->text().toUtf8().constData());
					box->button(QMessageBox::Yes)->click();
					return;
				}
				if (test == "early") {
					bool ok = box->windowTitle() != loc("録画完了", "Recording complete") &&
						  box->text().contains(loc("再生前に録画を停止",
									   "Recording stopped before playback")) &&
						  box->text().contains(loc("もう一度「録画」", "Click Record again"));
					blog(LOG_INFO, "BC TEST early %s", ok ? "PASS" : "FAIL");
					messages->stop();
					box->close();
					QTimer::singleShot(500, win, &QWidget::close);
					return;
				}
				if (box->windowTitle() != loc("録画完了", "Recording complete")) {
					blog(LOG_ERROR, "BC TEST recording FAIL %s", box->text().toUtf8().constData());
					messages->stop();
					box->close();
					QTimer::singleShot(200, win, &QWidget::close);
					return;
				}
				auto last = obs_frontend_get_last_recording();
				QFileInfo file(QString::fromUtf8(last));
				bfree(last);
				auto shown = QDir::fromNativeSeparators(box->text() + "\n" + box->informativeText());
				blog(LOG_INFO, "BC TEST completion %s", shown.toUtf8().constData());
				bool ok = file.isFile() && file.size() > 0 && shown.contains(file.fileName()) &&
					  shown.contains(file.absolutePath()) &&
					  shown.contains(loc("再生開始から録画停止の通知まで",
							     "Playback start to OBS stop notification"));
				box->close();
				if (test != "external") {
					messages->stop();
					if (ok)
						blog(LOG_INFO, "BC TEST finished");
					else
						blog(LOG_ERROR, "BC TEST recording path FAIL");
					QTimer::singleShot(1500, win, &QWidget::close);
				}
				return;
			}
		});
		messages->start(100);
		if (test == "chat") {
			checkChat(win, dock, text, root);
			return;
		}

		if (test == "external") {
			auto phase = new QTimer(win);
			auto rec = dock->findChild<QPushButton *>("record");
			QObject::connect(
				phase, &QTimer::timeout, win,
				[win, rec, phase, state = 0, ticks = 0, ok = true]() mutable {
					if (++ticks > 200) {
						phase->stop();
						blog(LOG_ERROR, "BC TEST timeout");
						return;
					}
					switch (state) {
					case 0:
						if (obs_frontend_recording_active() && ticks > 12) {
							obs_frontend_recording_stop();
							state++;
						}
						break;
					case 1:
						if (!obs_frontend_recording_active() && rec->isEnabled()) {
							obs_frontend_recording_start();
							state++;
						}
						break;
					case 2:
						if (obs_frontend_recording_active()) {
							rec->click();
							ok = dismissError().contains(loc("OBSで録画中", "OBS is already recording"));
							state++;
							ticks = 0;
						}
						break;
					case 3:
						if (ticks > 80) {
							ok = ok && obs_frontend_recording_active();
							obs_frontend_recording_stop();
							state++;
						}
						break;
					case 4:
						if (!obs_frontend_recording_active()) {
							phase->stop();
							blog(LOG_INFO, "BC TEST external %s", ok ? "PASS" : "FAIL");
							QTimer::singleShot(1500, win, &QWidget::close);
						}
						break;
					}
				});
			phase->start(100);
			rec->click();
			return;
		}
		dock->findChild<QPushButton *>("record")->click();
	});
}
bool obs_module_load(void)
{
	obs_frontend_add_event_callback(run, nullptr);
	return true;
}
void obs_module_unload(void)
{
	obs_frontend_remove_event_callback(run, nullptr);
}
