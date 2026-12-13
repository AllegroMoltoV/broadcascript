// Test-only OBS module. Never installed with Broadcascript.
#include <obs-module.h>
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
