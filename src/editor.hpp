#pragma once
#include <QtWidgets/QtWidgets>
#include <future>
#include "sandbox.h"
#include "language.hpp"
namespace bc {
class Highlight : public QSyntaxHighlighter {
public:
	using QSyntaxHighlighter::QSyntaxHighlighter;
	void highlightBlock(const QString &text) override
	{
		static const QRegularExpression tokens(
			R"js((//.*)|("(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*')|\b(?:const|let|var|for|if|else|return|function|true|false|image|audio|source|say|captions|captionStyle|wait|scene|at|parallel)\b)js");
		bool dark = QApplication::palette().color(QPalette::Base).lightness() < 130;
		auto it = tokens.globalMatch(text);
		while (it.hasNext()) {
			auto m = it.next();
			setFormat(int(m.capturedStart()), int(m.capturedLength()),
				  QColor(m.hasCaptured(1)   ? (dark ? "#8db996" : "#36703c")
					 : m.hasCaptured(2) ? (dark ? "#ecc08b" : "#a14313")
							    : (dark ? "#8dc6ff" : "#2259a3")));
		}
	}
};
class ScriptEditor : public QPlainTextEdit {
	QWidget *gutter = new QWidget(this);
	QTimer debounce, poll;
	std::future<QString> job;
	QString requested, worker;
	int margin() const { return 12 + fontMetrics().horizontalAdvance('9') * QString::number(blockCount()).size(); }
	void geometryChanged()
	{
		setViewportMargins(margin(), 0, 0, 0);
		gutter->setGeometry(0, 0, margin(), height());
		gutter->update();
	}
	bool eventFilter(QObject *obj, QEvent *event) override
	{
		if (obj != gutter || event->type() != QEvent::Paint)
			return QPlainTextEdit::eventFilter(obj, event);
		QPainter p(gutter);
		p.setPen(palette().color(QPalette::PlaceholderText));
		for (auto b = firstVisibleBlock(); b.isValid(); b = b.next()) {
			int y = int(blockBoundingGeometry(b).translated(contentOffset()).top());
			if (y > height())
				break;
			p.drawText(0, y, margin() - 6, fontMetrics().height(), Qt::AlignRight | Qt::AlignVCenter,
				   QString::number(b.blockNumber() + 1));
		}
		return true;
	}
	void resizeEvent(QResizeEvent *e) override
	{
		QPlainTextEdit::resizeEvent(e);
		geometryChanged();
	}
	void diagnose()
	{
		if (job.valid()) {
			debounce.start();
			return;
		}
		requested = toPlainText();
		auto source = QJsonDocument(QJsonArray{requested}).toJson(QJsonDocument::Compact);
		job = std::async(std::launch::async, [exe = worker, source]() -> QString {
			try {
				// Compile the function body without invoking it.
				evaluate(QDir::toNativeSeparators(exe).toStdWString(),
					 ("Function(" + source + "[0]);'OK'").toStdString());
				return {};
			} catch (const std::exception &e) {
				return QString::fromUtf8(e.what());
			}
		});
		poll.start();
	}

public:
	QLabel *diagnostic = new QLabel;
	void setup(QString exe)
	{
		worker = exe;
		diagnostic->setWordWrap(true);
		diagnostic->setTextFormat(Qt::PlainText);
		diagnostic->hide();
		new Highlight(document());
		gutter->installEventFilter(this);
		connect(this, &QPlainTextEdit::blockCountChanged, this, [this] { geometryChanged(); });
		connect(this, &QPlainTextEdit::updateRequest, this, [this] { gutter->update(); });
		debounce.setSingleShot(true);
		debounce.setInterval(700);
		connect(&debounce, &QTimer::timeout, this, [this] { diagnose(); });
		poll.setInterval(100);
		connect(&poll, &QTimer::timeout, this, [this] {
			if (job.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
				return;
			poll.stop();
			auto err = job.get();
			if (requested != toPlainText() || err.isEmpty())
				return;
			auto line = QRegularExpression("(?:<input>|<anonymous>|anonymous):(\\d+)").match(err);
			int n = line.captured(1).toInt();
			QString msg = err.section('\n', 0, 0);
			if (n > 0 && n <= blockCount()) {
				QTextEdit::ExtraSelection mark;
				mark.cursor = QTextCursor(document()->findBlockByNumber(n - 1));
				mark.format.setProperty(QTextFormat::FullWidthSelection, true);
				mark.format.setBackground(QColor(214, 55, 65, 80));
				setExtraSelections({mark});
				msg = QString(loc("%1行目　", "Line %1  ")).arg(n) + msg;
			}
			diagnostic->setText(msg);
			diagnostic->show();
		});
		resetCheck();
	}
	void resetCheck()
	{
		diagnostic->hide();
		setExtraSelections({});
		geometryChanged();
		if (!worker.isEmpty())
			debounce.start();
	}
};
} // namespace bc
