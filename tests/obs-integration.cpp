// Test-only OBS module. Never installed with Broadcascript.
#include <obs-module.h>
#include <obs.hpp>
#include <obs-frontend-api.h>
#include <QtWidgets/QtWidgets>
#include "assistant.hpp"
#include <windows.h>
OBS_DECLARE_MODULE()
static void offlineAI(const QString &root)
{
	try {
		auto key = QUuid::createUuid().toByteArray();
		auto encrypted = bc::protectKey(key, true);
		bool ok = key != encrypted && bc::protectKey(encrypted, false) == key;
		encrypted[0] ^= 1;
		try {
			bc::protectKey(encrypted, false);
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
		if (box && box->isVisible() && box->windowTitle() != "録画完了" && box->windowTitle() != "録画を開始") {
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
				       saved.endsWith("wait(2);") && transcript.contains("更新しました");
				blog(LOG_INFO, "BC TEST input=%d animated=%d retained=%d playing=%d saved=%d notice=%d",
				     ok, animated, input->toPlainText() == "下書き", stop->isEnabled(),
				     saved.endsWith("wait(2);"), transcript.contains("更新しました"));
				stop->click();
				chat->grab().save(root + "/chat.png");
				input->setPlainText("edit");
				send->click();
				editor->appendPlainText("// manual");
				break;
			case 1:
				pass = saved.endsWith("// manual") && transcript.contains("依頼後の編集");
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
				pass = transcript.contains("開始時刻") && saved == "// external";
				input->setPlainText("empty");
				send->click();
				break;
			case 4:
				pass = transcript.contains("回答が空");
				input->setPlainText("fail");
				send->click();
				break;
			case 5:
				pass = transcript.contains("Mock failure") && transcript.count("更新しました") == 1 &&
				       rec->isEnabled();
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
				       transcript.contains("保存できません") && transcript.count("更新しました") == 1;
				input->setPlainText("edit");
				send->click();
				break;
			case 7:
				pass = saved.contains("captionStyle(") && transcript.count("更新しました") == 2 &&
				       editor->toPlainText().toUtf8() == saved &&
				       chat->horizontalScrollBar()->maximum() == 0;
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
	if (e == OBS_FRONTEND_EVENT_RECORDING_STARTED && qEnvironmentVariable("BROADCA_CASE") == "delayed" &&
	    QFile::exists(QCoreApplication::applicationDirPath() + "/../../portable_mode.txt")) {
		// Simulate a busy UI thread before the first playback timer event.
		QThread::msleep(450);
		blog(LOG_INFO, "BC TEST delayed recording start");
	}
	if (e != OBS_FRONTEND_EVENT_FINISHED_LOADING)
		return;
	auto root = QDir::fromNativeSeparators(qEnvironmentVariable("BROADCA_TEST"));
	if (root.isEmpty() || !QFile::exists(QCoreApplication::applicationDirPath() + "/../../portable_mode.txt"))
		return;
	auto win = static_cast<QWidget *>(obs_frontend_get_main_window());
	QTimer::singleShot(1800, win, [root, win] {
		auto dock = win->findChild<QWidget *>("BroadcascriptEditor");
		if (!dock) {
			blog(LOG_ERROR, "BC TEST missing dock");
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
		auto text = dock->findChild<QPlainTextEdit *>("mainJS");
		if (!text ||
		    text->toPlainText() != QString::fromUtf8(readBytes(root + "/main.js")).replace("\r\n", "\n")) {
			blog(LOG_ERROR, "BC TEST project open FAIL");
			win->close();
			return;
		}
		QFile sample(root + "/sample.js");
		auto test = qEnvironmentVariable("BROADCA_CASE");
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
			bool ok = topics && body && dialog->isVisible() && topics->count() > 1;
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
		if (test == "conflict") {
			auto file = root + "/main.js";
			auto external = readBytes(file) + "\n// external change";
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
				dialog->findChild<QPushButton *>("useDisk")->click();
				QTimer::singleShot(1000, win, [=] {
					bool ok = kept && text->toPlainText().endsWith("// external change") &&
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
		if (test == "restore") {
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
						     dismissError().contains("削除") ? "PASS" : "FAIL");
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
		if (test == "check") {
			auto verify = dock->findChild<QPushButton *>("play");
			auto label = dock->findChild<QLabel *>("status");
			auto reject = [&](QString code, QString match) {
				text->setPlainText(code);
				verify->click();
				return dismissError().contains(match) && verify->isEnabled();
			};
			bool ok =
				reject("captionStyle({size:-1});say('audio/a.wav','test')", "字幕") &&
				reject("captions('x');captionStyle({});say('audio/a.wav','test')", "標準字幕") &&
				reject("image('../secret.png').show();wait(1)", "素材") &&
				reject("image('images/card.png').moveTo(1,2,3);image('images/card.png').position(1,2)",
				       "重複") &&
				reject("say('audio/not-found.wav','test')", "not-found.wav");
			text->setPlainText("image('images/card.png').show();wait(3)");
			dock->findChild<QPushButton *>("play")->click();
			QTimer::singleShot(400, win, [win, dock, label, ok] {
				dock->findChild<QPushButton *>("stop")->click();
				bool passed = ok && label->text().contains("停止");
				blog(LOG_INFO, "BC TEST validation and stop %s", passed ? "PASS" : "FAIL");
				QTimer::singleShot(500, win, &QWidget::close);
			});
			return;
		}
		auto messages = new QTimer(win);
		QObject::connect(messages, &QTimer::timeout, win, [win, messages, test] {
			for (auto widget : QApplication::topLevelWidgets()) {
				auto box = qobject_cast<QMessageBox *>(widget);
				if (!box || !box->isVisible())
					continue;
				if (box->windowTitle() == "録画を開始") {
					box->button(QMessageBox::Yes)->click();
					return;
				}
				if (box->windowTitle() != "録画完了")
					continue;
				auto last = obs_frontend_get_last_recording();
				QFileInfo file(QString::fromUtf8(last));
				bfree(last);
				auto shown = QDir::fromNativeSeparators(box->text() + "\n" + box->informativeText());
				bool ok = file.isFile() && file.size() > 0 && shown.contains(file.fileName()) &&
					  shown.contains(file.absolutePath());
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
			QObject::connect(phase, &QTimer::timeout, win,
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
								 ok = dismissError().contains("他の出力");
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
								 blog(LOG_INFO, "BC TEST external %s",
								      ok ? "PASS" : "FAIL");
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
