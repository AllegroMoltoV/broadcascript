#include <QtCore/QtCore>
#include <stdexcept>
#include "language.hpp"
namespace bc {
QByteArray requestAI(QByteArray key, const QByteArray &payload)
{
	if (key != "bc-test-only" || !payload.contains("captionStyle"))
		throw std::runtime_error("Invalid test input");
	auto body = QJsonDocument::fromJson(payload).object();
	if (!body["instructions"].toString().contains(loc("Respond in Japanese.", "Respond in English.")))
		throw std::runtime_error("Unexpected response language");
	auto content = body["input"].toArray().first().toObject()["content"].toArray();
	auto metadata = QJsonDocument::fromJson(content.first().toObject()["text"].toString().toUtf8()).object();
	if (!metadata["width"].toInt() || !metadata["height"].toInt())
		throw std::runtime_error("Missing canvas size");
	for (auto item : metadata["items"].toArray()) {
		auto fields = item.toObject().keys();
		if (fields !=
		    QStringList{"height", "key", "name", "scene", "sx", "sy", "type", "visible", "width", "x", "y"})
			throw std::runtime_error("Unexpected source metadata");
	}
	auto message = content.last().toObject()["text"].toString();
	if (message.contains("blocked-request"))
		throw std::runtime_error("Unexpected blocked request");
	auto task = message.section("Request:\n", -1);
	QThread::msleep(850);
	QString script = "image(\"images/card.png\").show();wait(2);";
	QString msg = loc("画像を2秒間表示します。", "Show the image for two seconds.");
	if (task == "question") {
		script.clear();
		msg = loc("開始時刻を教えてください。", "What start time should I use?");
	}
	if (task == "empty") {
		script.clear();
		msg.clear();
	}
	if (task == "fail")
		throw std::runtime_error("Mock failure");
	if (task == "edit")
		script = R"js(captionStyle({size:40,background:{radius:12,opacity:0.5}});
image("images/card.png").position(420,110).show();
wait(0.5);
say("audio/a.wav","Updated script");
wait(0.5);)js";
	QJsonObject draft{{"message", msg}, {"script", script}};
	QJsonObject part{{"type", "output_text"}, {"text", QString::fromUtf8(QJsonDocument(draft).toJson())}};
	return QJsonDocument(QJsonObject{{"status", "completed"},
					 {"output", QJsonArray{QJsonObject{{"content", QJsonArray{part}}}}}})
		.toJson();
}
} // namespace bc
