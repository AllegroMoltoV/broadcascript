#pragma once
#include "script.hpp"
#include <QtGui/QtGui>
#include <obs.h>

namespace bc {
// Only styled captions use this private source. Its canvas never changes size.
struct CaptionCanvas {
	uint32_t width = 0, height = 0;
	gs_texture_t *texture = nullptr;
	QPoint origin;
	CaptionCanvas()
	{
		obs_video_info video{};
		obs_get_video_info(&video);
		width = video.base_width;
		height = video.base_height;
	}
	~CaptionCanvas()
	{
		obs_enter_graphics();
		gs_texture_destroy(texture);
		obs_leave_graphics();
	}
	void upload(const QImage &image, QPoint pos)
	{
		obs_enter_graphics();
		gs_texture_destroy(texture);
		origin = pos;
		const uint8_t *pixels = image.constBits();
		texture = image.isNull() ? nullptr
					 : gs_texture_create(image.width(), image.height(), GS_BGRA, 1, &pixels, 0);
		obs_leave_graphics();
		require(image.isNull() || texture,
			loc("字幕の描画に失敗しました。OBSを再起動してから再生してください。",
			    "Could not render captions. Restart OBS and try again."));
	}
	void render(gs_effect_t *effect)
	{
		if (!texture)
			return;
		gs_matrix_push();
		gs_matrix_translate3f(float(origin.x()), float(origin.y()), 0);
		gs_blend_state_push();
		gs_blend_function(GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
		gs_effect_set_texture(gs_effect_get_param_by_name(effect, "image"), texture);
		gs_draw_sprite(texture, 0, 0, 0);
		gs_blend_state_pop();
		gs_matrix_pop();
	}
};
inline void registerCaptions()
{
	obs_source_info info{};
	info.id = "broadcascript_captions";
	info.type = OBS_SOURCE_TYPE_INPUT;
	info.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CAP_DISABLED;
	info.get_name = [](void *) {
		return "Broadcascript Captions";
	};
	info.create = [](obs_data_t *, obs_source_t *) -> void * {
		return new CaptionCanvas;
	};
	info.destroy = [](void *d) {
		delete static_cast<CaptionCanvas *>(d);
	};
	info.get_width = [](void *d) {
		return static_cast<CaptionCanvas *>(d)->width;
	};
	info.get_height = [](void *d) {
		return static_cast<CaptionCanvas *>(d)->height;
	};
	info.video_render = [](void *d, gs_effect_t *effect) {
		static_cast<CaptionCanvas *>(d)->render(effect);
	};
	obs_register_source(&info);
}

struct CaptionStyle {
	QFont font;
	QColor ink, back, edge, shade;
	double padding, radius, stroke, anchor;
	QPointF offset, position;
	QSize size;
	static double number(QJsonObject obj, QString key, double fallback, double low, double high)
	{
		if (!obj.contains(key))
			return fallback;
		auto n = obj[key].toDouble(low - 1);
		requireScript(n >= low && n <= high,
			      QString(loc("字幕の%1に指定した値が範囲外です。%2〜%3の数値を指定してください。",
					  "Caption %1 must be between %2 and %3."))
				      .arg(key)
				      .arg(low)
				      .arg(high));
		return n;
	}
	static QColor color(QJsonObject obj, QString fallback)
	{
		auto hex = obj.value("color").toString(fallback);
		requireScript(QRegularExpression("^#[0-9a-fA-F]{6}$").match(hex).hasMatch(),
			      loc("字幕の色を #RRGGBB で指定してください", "Use #RRGGBB for caption colors."));
		return QColor(hex);
	}
	CaptionStyle(const QJsonObject &o, int w, int h) : size(w, h)
	{
		for (auto name : {"background", "outline", "shadow", "position"})
			requireScript(!o.contains(name) || o[name].isObject(),
				      loc("字幕の書式が無効です。次の項目をオブジェクトで指定してください。対象　",
					  "Invalid caption style. Use an object for the following property.\n") +
					      QString(name));
		font.setFamily(o["font"].toString("Yu Gothic UI"));
		font.setPixelSize(qRound(number(o, "size", h / 20., 1, h)));
		font.setBold(o["bold"].toBool(true));
		ink = color(o, "#ffffff");
		auto bg = o["background"].toObject(), line = o["outline"].toObject(), shadow = o["shadow"].toObject(),
		     pos = o["position"].toObject();
		back = color(bg, "#000000");
		back.setAlphaF(float(number(bg, "opacity", o.contains("background") ? .5 : 0, 0, 1)));
		padding = number(bg, "padding", bg.isEmpty() ? 0 : 12, 0, h);
		radius = number(bg, "radius", 0, 0, h);
		edge = color(line, "#000000");
		stroke = number(line, "width", 0, 0, h);
		shade = color(shadow, "#000000");
		shade.setAlphaF(float(number(shadow, "opacity", o.contains("shadow") ? .6 : 0, 0, 1)));
		offset = {number(shadow, "x", 3, -w, w), number(shadow, "y", 3, -h, h)};
		auto align = o["align"].toString("center");
		requireScript(
			align == "left" || align == "center" || align == "right",
			loc("字幕の揃え方に使えない値です。alignにはleft、center、rightのいずれかを指定してください。",
			    "Invalid caption alignment. Use left, center or right for align."));
		anchor = align == "left" ? 0 : align == "right" ? 1 : .5;
		position = {number(pos, "x", w * (.06 + .88 * anchor), 0, w), number(pos, "y", h * .94, 0, h)};
	}
	void draw(const QString &text, CaptionCanvas *canvas) const
	{
		if (text.isEmpty()) {
			if (canvas)
				canvas->upload({}, {});
			return;
		}
		QPainterPath glyphs;
		QFontMetricsF metrics(font);
		double y = 0;
		const QString tooLarge =
			loc("字幕が画面に収まりません。文字サイズ、位置、改行を調整してください。",
			    "The caption does not fit on screen. Adjust the font size, position or line breaks.");
		for (const auto &line : text.split('\n')) {
			requireScript(y < size.height() && metrics.horizontalAdvance(line) <= size.width(), tooLarge);
			QPainterPath path;
			path.addText(0, 0, font, line);
			auto box = path.boundingRect();
			glyphs.addPath(path.translated(-box.left() - anchor * box.width(), y));
			y += metrics.lineSpacing();
		}
		if (glyphs.isEmpty()) {
			if (canvas)
				canvas->upload({}, {});
			return;
		}
		auto bounds = glyphs.boundingRect();
		auto region = bounds.adjusted(-stroke, -stroke, stroke, stroke);
		if (shade.alpha())
			region = region.united(bounds.translated(offset));
		if (back.alpha())
			region.adjust(-padding, -padding, padding, padding);
		auto delta = position - QPointF(region.left() + anchor * region.width(), region.bottom());
		auto rect = region.translated(delta).toAlignedRect();
		requireScript(QRect(QPoint(), size).contains(rect), tooLarge);
		if (!canvas)
			return;
		QImage image(rect.size(), QImage::Format_ARGB32_Premultiplied);
		require(!image.isNull(),
			loc("字幕の画像を作成できません。文字サイズや行数を減らしてから再生してください。",
			    "Could not create a caption image. Reduce the font size or number of lines."));
		image.fill(Qt::transparent);
		QPainter painter(&image);
		painter.setRenderHint(QPainter::Antialiasing);
		painter.translate(delta - QPointF(rect.topLeft()));
		painter.setPen(Qt::NoPen);
		painter.setBrush(back);
		painter.drawRoundedRect(region, radius, radius);
		if (shade.alpha())
			painter.fillPath(glyphs.translated(offset), shade);
		if (stroke > 0)
			painter.strokePath(glyphs, QPen(edge, 2 * stroke, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
		painter.fillPath(glyphs, ink);
		painter.end();
		canvas->upload(image, rect.topLeft());
	}
};
} // namespace bc
