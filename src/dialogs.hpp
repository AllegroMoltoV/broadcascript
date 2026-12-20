#pragma once
#include "assistant.hpp"
namespace bc {
inline QPushButton *action(QLayout *box, QString title, QString id = {})
{
	auto b = new QPushButton(title);
	b->setObjectName(id);
	box->addWidget(b);
	return b;
}
inline int compareScripts(QWidget *parent, QString left, QString right, const QString &warning)
{
	QDialog dialog(parent);
	dialog.setObjectName("conflict");
	dialog.setWindowTitle(loc("スクリプトの変更が競合しています", "Conflicting script changes"));
	auto layout = new QVBoxLayout(&dialog);
	auto note = new QLabel(warning.isEmpty()
				       ? loc("残す内容を選んでください。「閉じる」で選択を保留し、次回も比較できます。",
					     "Choose which version to keep. Close to decide later.")
				       : warning);
	note->setWordWrap(true);
	layout->addWidget(note);
	auto row = new QHBoxLayout;
	layout->addLayout(row);
	auto code = [&](QString label, QString text) {
		auto col = new QVBoxLayout;
		row->addLayout(col);
		col->addWidget(new QLabel(label));
		auto view = new QPlainTextEdit(text);
		view->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
		view->setReadOnly(true);
		view->setLineWrapMode(QPlainTextEdit::NoWrap);
		col->addWidget(view);
		return view;
	};
	auto a = code(loc("OBSで編集中", "Editing in OBS"), left);
	auto b = code(loc("外部で保存済み", "Saved externally"), right);
	auto l = left.split('\n'), r = right.split('\n');
	qsizetype head = 0, tail = 0, n = std::min(l.size(), r.size());
	while (head < n && l[head] == r[head])
		++head;
	while (tail < n - head && l[l.size() - 1 - tail] == r[r.size() - 1 - tail])
		++tail;
	for (auto v : {a, b}) {
		auto doc = v->document();
		QList<QTextEdit::ExtraSelection> marks;
		for (int i = int(head); i < doc->blockCount() - tail; i++) {
			QTextEdit::ExtraSelection m;
			m.cursor = QTextCursor(doc->findBlockByNumber(i));
			m.format.setBackground(v == a ? QColor(215, 70, 60, 65) : QColor(35, 175, 100, 65));
			m.format.setProperty(QTextFormat::FullWidthSelection, true);
			marks.append(m);
		}
		v->setExtraSelections(marks);
		if (!marks.isEmpty())
			v->setTextCursor(marks.first().cursor);
	}
	auto bottom = new QHBoxLayout;
	layout->addLayout(bottom);
	bottom->addStretch();
	auto add = [&](QString name, QString id, int result) {
		auto button = action(bottom, name, id);
		button->setAutoDefault(false);
		QObject::connect(button, &QPushButton::clicked, &dialog, [&dialog, result] { dialog.done(result); });
	};
	add(loc("閉じる", "Close"), "cancel", 0);
	add(loc("外部の内容を使う", "Use external version"), "useDisk", 2);
	add(loc("OBSの内容を使う", "Use OBS version"), "useEditor", 1);
	dialog.resize(880, 530);
	return dialog.exec();
}
inline void showHelp(QWidget *parent, QString data)
{
	auto raw = QString::fromUtf8(readFile(data + loc("/help.md", "/help.en.md")));
	raw.replace("\r\n", "\n");
	auto dialog = new QDialog(parent);
	dialog->setObjectName("helpDialog");
	dialog->setWindowTitle(loc("Broadcascript ヘルプ", "Broadcascript Help"));
	dialog->setAttribute(Qt::WA_DeleteOnClose);
	auto col = new QVBoxLayout(dialog);
	auto row = new QHBoxLayout;
	col->addLayout(row);
	auto list = new QListWidget;
	list->setObjectName("helpTopics");
	list->setMaximumWidth(210);
	row->addWidget(list);
	auto view = new QTextBrowser;
	view->setObjectName("helpText");
	view->setOpenLinks(false);
	row->addWidget(view, 1);
	auto copy = new QMenu(dialog);
	auto choose = action(col, loc("使用例をコピー", "Copy example"));
	choose->setMenu(copy);
	QStringList pages;
	for (auto page : raw.split(QRegularExpression("(?m)^# "), Qt::SkipEmptyParts)) {
		if (page.trimmed().isEmpty())
			continue;
		auto topic = page.section('\n', 0, 0);
		list->addItem(topic);
		if (topic == loc("コマンド一覧", "Commands")) {
			auto sections = page.split(QRegularExpression("(?m)^## "));
			pages << "# " + sections.takeFirst();
			for (auto section : sections) {
				list->addItem("  · " + section.section('\n', 0, 0));
				pages << "## " + section;
			}
			continue;
		}
		pages << "# " + page;
	}
	require(!pages.isEmpty(), loc("ヘルプの目次を読み込めません。", "Could not read the help contents."));
	pages.last() = QString(
		loc("# Broadcascript\n\nバージョン " BROADCA_VERSION, "# Broadcascript\n\nVersion " BROADCA_VERSION));
	QObject::connect(list, &QListWidget::currentRowChanged, dialog, [=](int i) {
		if (i < 0)
			return;
		auto page = pages[i];
		view->setMarkdown(page);
		view->moveCursor(QTextCursor::Start);
		copy->clear();
		QRegularExpression re("```(?:js|javascript)?\\s*\\n([\\s\\S]*?)```");
		auto matches = re.globalMatch(page);
		while (matches.hasNext()) {
			auto m = matches.next();
			auto snippet = m.captured(1).trimmed();
			copy->addAction(snippet.section('\n', 0, 0).left(50), dialog,
					[=] { QApplication::clipboard()->setText(snippet); });
		}
		choose->setVisible(!copy->isEmpty());
	});
	list->setCurrentRow(0);
	dialog->resize(820, 560);
	dialog->show();
}
inline QString durationText(double t)
{
	return QString("%1:%2").arg(int(t) / 60, 2, 10, QChar('0')).arg(int(t) % 60, 2, 10, QChar('0'));
}
} // namespace bc
