// Test-only OBS module. Never installed with Broadcascript.
#include <obs-module.h>
#include <obs.hpp>
#include <obs-frontend-api.h>
#include <QtWidgets/QtWidgets>
OBS_DECLARE_MODULE()
static void run(obs_frontend_event e, void *)
{
	if (e != OBS_FRONTEND_EVENT_FINISHED_LOADING)
		return;
	auto root = qEnvironmentVariable("BROADCA_TEST");
	if (root.isEmpty() || !QFile::exists(QCoreApplication::applicationDirPath() + "/../../portable_mode.txt"))
		return;
	auto win = static_cast<QWidget *>(obs_frontend_get_main_window());
	QTimer::singleShot(1800, win, [root, win] {
		auto dock = win->findChild<QWidget *>("BroadcascriptEditor");
		if (!dock) {
			blog(LOG_ERROR, "BC TEST missing dock");
			return;
		}
		auto path = dock->findChild<QLineEdit *>();
		if (!QFile::exists(root + "/main.js")) {
			path->setText(root);
			QMetaObject::invokeMethod(path, "returnPressed");
			if (!QFile::exists(root + "/.claude/skills/broadcascript/SKILL.md") ||
			    !QFile::exists(root + "/.agents/skills/broadcascript/SKILL.md"))
				return;
			blog(LOG_INFO, "BC TEST created project");
			QTimer::singleShot(500, win, &QWidget::close);
			return;
		}
		path->setText(root);
		QMetaObject::invokeMethod(path, "returnPressed");
		auto text = dock->findChild<QPlainTextEdit *>("mainJS");
		QFile sample(root + "/sample.js");
		if (sample.open(QIODevice::ReadOnly))
			text->setPlainText(QString::fromUtf8(sample.readAll()));
		auto test = qEnvironmentVariable("BROADCA_CASE");
		if (test == "restore") {
			auto label = dock->findChild<QLabel *>("status");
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
			dock->findChild<QPushButton *>("refresh")->click();
			QFile index(root + "/scene.json");
			if (!index.open(QIODevice::ReadOnly))
				return;
			auto key = QJsonDocument::fromJson(index.readAll())
					   .object()["items"]
					   .toArray()
					   .at(0)
					   .toObject()["key"]
					   .toString();
			text->setPlainText("const a=source('" + key + "');a.position(120,220);a.set('test');wait(4);");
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
						     label->text().contains("削除") ? "PASS" : "FAIL");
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
			auto verify = dock->findChild<QPushButton *>("check");
			auto label = dock->findChild<QLabel *>("status");
			auto reject = [&](QString code, QString match) {
				text->setPlainText(code);
				verify->click();
				return label->text().contains(match);
			};
			bool ok =
				reject("image('../secret.png').show();wait(1)", "素材") &&
				reject("image('images/card.png').moveTo(1,2,3);image('images/card.png').position(1,2)",
				       "重複") &&
				reject("say('audio/not-found.wav','test')", "Missing audio");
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
		if (test == "external") {
			auto phase = new QTimer(win);
			auto rec = dock->findChild<QPushButton *>("record");
			auto label = dock->findChild<QLabel *>("status");
			QObject::connect(
				phase, &QTimer::timeout, win,
				[win, rec, label, phase, state = 0, ticks = 0, ok = true]() mutable {
					if (auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
					    box && box->windowTitle() == "録画する音声")
						box->button(QMessageBox::Yes)->click();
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
							ok = label->text().contains("他の出力");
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
		auto timer = new QTimer(win);
		auto label = dock->findChild<QLabel *>("status");
		QObject::connect(timer, &QTimer::timeout, win, [win, timer, label] {
			if (auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			    box && box->windowTitle() == "録画する音声")
				box->button(QMessageBox::Yes)->click();
			if (label->text() == "完了") {
				timer->stop();
				blog(LOG_INFO, "BC TEST finished");
				QTimer::singleShot(1500, win, &QWidget::close);
			}
		});
		timer->start(100);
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
