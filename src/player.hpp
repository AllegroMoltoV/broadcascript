#pragma once
#include <obs.hpp>
#include <QScopeGuard>
#include <obs-frontend-api.h>
#include "audio.hpp"
#include "captions.hpp"

namespace bc {
inline QString nameOf(obs_source_t *s)
{
	return QString::fromUtf8(obs_source_get_name(s));
}
inline QString kind(obs_source_t *s)
{
	return QString::fromUtf8(obs_source_get_unversioned_id(s));
}
inline QString itemKey(obs_scene_t *scene, obs_sceneitem_t *item)
{
	return QString("%1:%2:%3")
		.arg(obs_source_get_uuid(obs_scene_get_source(scene)))
		.arg(obs_sceneitem_get_id(item))
		.arg(obs_source_get_uuid(obs_sceneitem_get_source(item)));
}
struct Inventory {
	QMap<QString, OBSSource> scenes;
	QMap<QString, OBSSceneItem> items;
	QJsonArray list;
	void restrictTo(const QSet<QString> &selected)
	{
		QJsonArray visible;
		for (const auto &v : list) {
			const auto key = v.toObject().value("key").toString();
			if (selected.contains(key))
				visible.append(v);
			else
				items.remove(key);
		}
		list = visible;
	}
	QJsonObject json(const Media &media)
	{
		obs_video_info vi{};
		obs_get_video_info(&vi);
		return {{"width", int(vi.base_width)},
			{"height", int(vi.base_height)},
			{"scenes", QJsonArray::fromStringList(scenes.keys())},
			{"items", list},
			{"files", media.list}};
	}
	Inventory()
	{
		obs_frontend_source_list all{};
		obs_frontend_get_scenes(&all);
		for (size_t i = 0; i < all.sources.num; i++) {
			auto s = all.sources.array[i];
			scenes[nameOf(s)] = s;
			obs_scene_enum_items(
				obs_scene_from_source(s),
				[](obs_scene_t *scene, obs_sceneitem_t *item, void *ptr) {
					auto &inv = *static_cast<Inventory *>(ptr);
					auto source = obs_sceneitem_get_source(item);
					auto parent = obs_scene_get_source(scene);
					auto key = itemKey(scene, item);
					inv.items[key] = item;
					obs_transform_info tr{};
					obs_sceneitem_get_info2(item, &tr);
					inv.list.append(QJsonObject{{"scene", nameOf(parent)},
								    {"name", nameOf(source)},
								    {"key", key},
								    {"type", kind(source)},
								    {"width", int(obs_source_get_width(source))},
								    {"height", int(obs_source_get_height(source))},
								    {"x", tr.pos.x},
								    {"y", tr.pos.y},
								    {"sx", tr.scale.x},
								    {"sy", tr.scale.y},
								    {"visible", obs_sceneitem_visible(item)}});
					return true;
				},
				this);
		}
		obs_frontend_source_list_free(&all);
	}
};
inline void setText(obs_source_t *src, QString text)
{
	OBSDataAutoRelease settings = obs_data_create();
	obs_data_set_string(settings, "text", text.toUtf8());
	obs_source_update(src, settings);
}
struct Item {
	OBSSceneItem ref;
	obs_transform_info before{};
	bool visible, owned;
	OBSSource transition[2];
	uint32_t ms[2]{};
	Item(obs_sceneitem_t *it, bool temporary) : ref(it), visible(obs_sceneitem_visible(it)), owned(temporary)
	{
		obs_sceneitem_get_info2(it, &before);
		for (int i = 0; i < 2; i++) {
			transition[i] = obs_sceneitem_get_transition(it, i != 0);
			ms[i] = obs_sceneitem_get_transition_duration(it, i != 0);
		}
	}
	void restoreTransitions()
	{
		for (int i = 0; i < 2; i++) {
			obs_sceneitem_set_transition(ref, i != 0, transition[i]);
			obs_sceneitem_set_transition_duration(ref, i != 0, ms[i]);
		}
	}
	void restore()
	{
		if (!obs_sceneitem_get_scene(ref))
			return;
		if (owned) {
			obs_sceneitem_remove(ref);
			return;
		}
		restoreTransitions();
		obs_sceneitem_set_info2(ref, &before);
		obs_sceneitem_set_visible(ref, visible);
	}
};
struct Layer {
	OBSSource source;
	std::vector<Item> items;
	bool owned = false, changedText = false, played = false, volumeChanged = false;
	QString text;
	float volume = 1;
	obs_media_state oldState{};
	int64_t position = 0;
	void restoreSource()
	{
		if (!source)
			return;
		if (played) {
			obs_source_media_stop(source);
			if (!owned && (oldState == OBS_MEDIA_STATE_PLAYING || oldState == OBS_MEDIA_STATE_PAUSED)) {
				obs_source_media_restart(source);
				obs_source_media_set_time(source, position);
				if (oldState == OBS_MEDIA_STATE_PAUSED)
					obs_source_media_play_pause(source, true);
			}
		}
		if (volumeChanged)
			obs_source_set_volume(source, volume);
		if (changedText && !owned)
			setText(source, text);
	}
	void remember()
	{
		volume = obs_source_get_volume(source);
		if (kind(source) == "ffmpeg_source") {
			oldState = obs_source_media_get_state(source);
			position = obs_source_media_get_time(source);
		}
	}
	void rememberText(QString operation)
	{
		OBSDataAutoRelease d = obs_source_get_settings(source);
		require(!obs_data_get_bool(d, "read_from_file"),
			QString(loc("「%1」はファイルから本文を読み込んでいるため、%2で文字を変更できません。"
				    "OBSでこのソースのプロパティを開き、「ファイルからの読み取り」をオフにしてください。または、"
				    "別のGDI+テキストを指定してください。",
				    "%1 reads its text from a file, so %2 cannot change it. Open the source properties in OBS and turn off Read from file, or choose another text source."))
				.arg(nameOf(source), operation));
		text = QString::fromUtf8(obs_data_get_string(d, "text"));
	}
};
struct Player {
	Media media;
	Track track;
	Timeline timeline;
	Inventory inv;
	OBSSourceAutoRelease original = obs_frontend_get_current_scene();
	int duration = obs_frontend_get_transition_duration();
	QMap<QString, Layer> layers;
	QStringList scenes;
	bool switched = false;
	int64_t period = 0, pass = 0;
	QString captionKey;
	QString displayed;
	std::unique_ptr<CaptionStyle> style;
	CaptionCanvas *canvas = nullptr;
	Layer &attach(QString key, obs_source_t *s, bool audio)
	{
		require(s,
			loc("OBSでソースを作成できません。必要なソースがOBSで利用できることを確認し、再度お試しください。対象　",
			    "Could not create the source. Check that it is available in OBS and try again.\n") +
				key);
		auto &l = layers[key];
		l.source = s;
		l.owned = true;
		for (auto &name : scenes) {
			// A source added during a stream must not appear before its first cue.
			struct Placement {
				obs_source_t *src;
				bool visible;
				obs_sceneitem_t *item;
			} placement{s, audio, nullptr};
			obs_scene_atomic_update(
				obs_scene_from_source(inv.scenes[name]),
				[](void *arg, obs_scene_t *scene) {
					auto &p = *static_cast<Placement *>(arg);
					p.item = obs_scene_add(scene, p.src);
					if (p.item)
						obs_sceneitem_set_visible(p.item, p.visible);
				},
				&placement);
			auto it = placement.item;
			require(it,
				loc("素材を配置できません。OBSで対象のシーンを開き直してから再生してください。対象　",
				    "Could not add this asset. Reopen the scene in OBS and click Play.\n") +
					key);
			l.items.emplace_back(it, true);
		}
		return l;
	}
	void compile(const QString &dir, const QString &data, const QByteArray &js)
	{
		require(original.Get() != nullptr,
			loc("再生するシーンがありません。OBSでシーンを作成して選択してください。",
			    "Create and select a scene in OBS before playing the script."));
		media.scan(dir, true);
		track.prepare(media);
		timeline.compile(data + "/../broadcascript-js.exe", readFile(data + "/timeline.js"), js, media);
		if (timeline.style.isObject()) {
			obs_video_info video{};
			obs_get_video_info(&video);
			style = std::make_unique<CaptionStyle>(timeline.style.toObject(), video.base_width,
							       video.base_height);
			for (auto &e : timeline.events)
				if (e.op == "say")
					style->draw(e.text, nullptr);
		}
	}
	void prepare(const QSet<QString> &selected)
	{
		inv.restrictTo(selected);
		scenes << nameOf(original);
		bool captions = false;
		QStringList visuals;
		captionKey = timeline.captionKey;
		for (auto &e : timeline.events) {
			if (e.op == "scene") {
				require(inv.scenes.contains(e.key),
					loc("指定したシーンがありません。OBSのシーン名とsceneの引数を合わせてください。\n対象　",
					    "Scene not found. Use the exact OBS scene name in scene().\n") +
						e.key);
				if (!scenes.contains(e.key))
					scenes << e.key;
			}
			captions |= e.op == "say";
		}
		for (auto &e : timeline.events) {
			if (e.op == "scene")
				continue;
			if (track.voices.contains(e.key)) {
				requireScript(
					QStringList{"play", "stop", "volume", "say"}.contains(e.op),
					loc("音声ファイルに使えない操作です。audioにはplay、stop、volumeを指定してください。",
					    "Audio files support only play, stop and volume."));
				continue;
			}
			if (!layers.contains(e.key)) {
				if (media.files.contains(e.key)) {
					auto a = media.files[e.key];
					OBSDataAutoRelease d = obs_data_create();
					const bool video = e.key.startsWith("videos/");
					obs_data_set_string(d, video ? "local_file" : "file", a.path.toUtf8());
					if (video) {
						obs_data_set_bool(d, "is_local_file", true);
						obs_data_set_bool(d, "restart_on_activate", true);
						obs_data_set_string(d, "ffmpeg_options",
								    "protocol_whitelist=file format_whitelist=mov");
					}
					OBSSourceAutoRelease s = obs_source_create_private(
						video ? "ffmpeg_source" : "image_source", e.key.toUtf8(), d);
					attach(e.key, s, false).played = video;
					visuals << e.key;
				} else {
					require(inv.items.contains(e.key),
						loc("指定した素材が見つかりません。「素材」でファイル名とOBSソースの選択を確認してください。\n対象　",
						    "Asset not found. Check file names and OBS source selection in Assets.\n") +
							e.key);
					auto &l = layers[e.key];
					auto item = inv.items[e.key];
					l.source = obs_sceneitem_get_source(item);
					l.items.emplace_back(item, false);
					l.remember();
				}
			}
			auto &l = layers[e.key];
			if (e.op == "text") {
				requireScript(
					kind(l.source) == "text_gdiplus",
					loc("setで本文を変更できるのはGDI+テキストだけです。「素材」で対象の識別キーを確認してください。",
					    "Only Text (GDI+) supports set. Check the scene item key in Assets."));
				l.rememberText("set");
			}
			if (e.op == "play" || e.op == "say" || e.op == "stop" || e.op == "volume") {
				requireScript(
					kind(l.source) == "ffmpeg_source",
					loc("このソースでは音声を操作できません。ローカルファイルを使うメディアソースを指定してください。対象　",
					    "Audio controls require a Media Source with a local file.\n") +
						e.key);
				OBSDataAutoRelease d = obs_source_get_settings(l.source);
				require(obs_data_get_bool(d, "is_local_file"),
					loc("ネットワーク上の素材を再生できません。OBSのメディアソースで「ローカルファイル」を選択してください。",
					    "Network media is not supported. Select Local File in the OBS Media Source properties."));
			}
		}
		if (track.src.Get())
			attach("::audio", track.src, true);
		if (!captions)
			captionKey.clear();
		if (captions && !captionKey.isEmpty()) {
			require(inv.items.contains(captionKey),
				loc("字幕ソースが見つかりません。「素材」でGDI+テキストを選び、captionsの識別キーを確認してください。",
				    "Caption source not found. Select Text (GDI+) in Assets and check the key in captions."));
			requireScript(
				!layers.contains(captionKey),
				loc("字幕専用のソースに別の操作が指定されています。captionsで使うソースへの操作を取り除いてください。",
				    "The caption source also has other commands. Remove those commands from the source used by captions."));
			auto &cap = layers[captionKey];
			cap.source = obs_sceneitem_get_source(inv.items[captionKey]);
			requireScript(
				kind(cap.source) == "text_gdiplus",
				loc("このソースに字幕を表示できません。captionsにGDI+テキストの識別キーを指定してください。",
				    "Use the scene item key for a Text (GDI+) source in captions."));
			cap.rememberText("captions");
			for (qsizetype i = 0; i < scenes.size(); ++i) {
				auto sc = obs_scene_from_source(inv.scenes[scenes[i]]);
				// Match the source itself, including when a scene contains multiple placements.
				obs_scene_enum_items(
					sc,
					[](obs_scene_t *, obs_sceneitem_t *item, void *arg) {
						auto &layer = *static_cast<Layer *>(arg);
						if (obs_sceneitem_get_source(item) != layer.source.Get() ||
						    !obs_sceneitem_visible(item))
							return true;
						layer.items.emplace_back(item, false);
						return false;
					},
					&cap);
				require(cap.items.size() == size_t(i + 1),
					loc("字幕を表示できません。シーン「",
					    "Cannot display captions. Open the scene “") +
						scenes[i] +
						loc("」に同じ字幕ソースを追加し、表示をオンにしてください。",
						    "” and add the same caption source with visibility on."));
				// Keep the user's sources in their original order.
				auto position = obs_sceneitem_get_order_position(cap.items.back().ref);
				for (const auto &key : visuals)
					obs_sceneitem_set_order_position(layers[key].items[i].ref, position++);
			}
		} else if (captions && style) {
			OBSSourceAutoRelease src =
				obs_source_create_private("broadcascript_captions", "Broadcascript Captions", nullptr);
			auto &layer = attach("", src, false);
			canvas = static_cast<CaptionCanvas *>(obs_obj_get_data(src));
			require(canvas, loc("字幕の描画を準備できません。OBSを再起動してから再生してください。",
					    "Cannot prepare captions. Restart OBS and try again."));
			for (auto &it : layer.items)
				obs_sceneitem_set_visible(it.ref, true);
		} else if (captions) {
			OBSDataAutoRelease settings = obs_data_create();
			OBSDataAutoRelease font = obs_data_create();
			obs_video_info v{};
			obs_get_video_info(&v);
			obs_data_set_string(font, "face", "Yu Gothic UI");
			obs_data_set_int(font, "size", std::max(16u, v.base_height / 20));
			obs_data_set_int(font, "flags", 1);
			obs_data_set_obj(settings, "font", font);
			obs_data_set_bool(settings, "outline", true);
			obs_data_set_int(settings, "outline_color", 0);
			obs_data_set_int(settings, "outline_size", 4);
			obs_data_set_string(settings, "align", "center");
			OBSSourceAutoRelease subtitle = obs_source_create_private(
				obs_get_latest_input_type_id("text_gdiplus"), "Broadcascript Captions", settings);
			auto &l = attach("", subtitle, false);
			for (auto &it : l.items) {
				obs_sceneitem_set_alignment(it.ref, OBS_ALIGN_BOTTOM);
				vec2 pos{v.base_width * .5f, v.base_height * .94f};
				obs_sceneitem_set_pos(it.ref, &pos);
				obs_sceneitem_set_visible(it.ref, true);
			}
		}
	}
	void freeze()
	{
		for (auto &l : layers) {
			if (l.played && obs_source_media_get_state(l.source) == OBS_MEDIA_STATE_PLAYING)
				obs_source_media_play_pause(l.source, true);
			for (auto &item : l.items)
				if (!item.owned && obs_sceneitem_get_scene(item.ref))
					item.restoreTransitions();
		}
		if (switched)
			obs_frontend_set_transition_duration(duration);
	}

	// OBS saves the scene collection before SCRIPTING_SHUTDOWN. Keep the originals
	// in that same save so a later load restores only matching scene items.
	void saveLayout(obs_data_t *modules)
	{
		OBSDataAutoRelease layout = obs_data_create();
		if (switched)
			obs_data_set_string(layout, "scene", obs_source_get_uuid(original));
		for (auto &l : layers) {
			if (l.owned)
				continue;
			for (auto &item : l.items) {
				auto scene = obs_sceneitem_get_scene(item.ref);
				if (!scene)
					continue;
				auto &t = item.before;
				OBSDataAutoRelease saved = obs_data_create();
				obs_data_set_double(saved, "x", t.pos.x);
				obs_data_set_double(saved, "y", t.pos.y);
				obs_data_set_double(saved, "sx", t.scale.x);
				obs_data_set_double(saved, "sy", t.scale.y);
				obs_data_set_double(saved, "rotation", t.rot);
				obs_data_set_bool(saved, "visible", item.visible);
				if (l.changedText)
					obs_data_set_string(saved, "text", l.text.toUtf8());
				if (l.volumeChanged)
					obs_data_set_double(saved, "volume", l.volume);
				obs_data_set_obj(layout, itemKey(scene, item.ref).toUtf8(), saved);
			}
		}
		obs_data_set_obj(modules, "broadcascript", layout);
	}
	static void loadLayout(obs_data_t *layout)
	{
		Inventory inv;
		for (auto it = inv.items.cbegin(); it != inv.items.cend(); ++it) {
			OBSDataAutoRelease saved = obs_data_get_obj(layout, it.key().toUtf8());
			if (!saved.Get())
				continue;
			auto item = it.value().Get();
			obs_transform_info t{};
			obs_sceneitem_get_info2(item, &t);
			t.pos.x = float(obs_data_get_double(saved, "x"));
			t.pos.y = float(obs_data_get_double(saved, "y"));
			t.scale.x = float(obs_data_get_double(saved, "sx"));
			t.scale.y = float(obs_data_get_double(saved, "sy"));
			t.rot = float(obs_data_get_double(saved, "rotation"));
			obs_sceneitem_set_info2(item, &t);
			obs_sceneitem_set_visible(item, obs_data_get_bool(saved, "visible"));
			auto src = obs_sceneitem_get_source(item);
			if (obs_data_has_user_value(saved, "text") && kind(src) == "text_gdiplus")
				setText(src, QString::fromUtf8(obs_data_get_string(saved, "text")));
			if (obs_data_has_user_value(saved, "volume"))
				obs_source_set_volume(src, float(obs_data_get_double(saved, "volume")));
		}
		auto uuid = obs_data_get_string(layout, "scene");
		for (auto &scene : inv.scenes)
			if (strcmp(obs_source_get_uuid(scene), uuid) == 0)
				obs_frontend_set_current_scene(scene);
	}
	~Player()
	{
		// A source can outlive its scene items. The destroy signal fires just before
		// FFmpeg closes the file, so enqueue cleanup behind that destruction task.
		using Cache = std::shared_ptr<QTemporaryDir>;
		Cache cache;
		for (auto &l : layers) {
			if (l.owned && l.source && kind(l.source) == "ffmpeg_source") {
				if (!cache)
					cache = std::make_shared<QTemporaryDir>(std::move(media.cache));
				signal_handler_connect(
					obs_source_get_signal_handler(l.source), "destroy",
					[](void *arg, calldata_t *) {
						// Posting directly from the destroy thread would execute inline.
						obs_queue_task(
							OBS_TASK_UI,
							[](void *p) {
								obs_queue_task(OBS_TASK_DESTROY, [](void *v) { delete static_cast<Cache *>(v); }, p, false);
							}, arg, false);
					},
					new Cache(cache));
			}
			l.restoreSource();
			for (auto &it : l.items)
				it.restore();
		}
		if (switched) {
			obs_frontend_set_transition_duration(duration);
			if (original.Get() && !obs_source_removed(original))
				obs_frontend_set_current_scene(original);
		}
	}
	double step(double elapsed)
	{
		const int64_t sample = llround(elapsed * rate);
		const bool rewind = period && sample / period != pass;
		const double now = period ? double(sample % period) / rate : elapsed;
		QString caption;
		// Publish image cuts together so the renderer cannot see a half-applied switch.
		using Cuts = std::vector<std::pair<obs_sceneitem_t *, bool>>;
		QMap<obs_scene_t *, Cuts> pending;
		auto flushCuts = [&] {
			for (auto it = pending.begin(); it != pending.end(); ++it)
				obs_scene_atomic_update(
					it.key(),
					[](void *data, obs_scene_t *) {
						for (auto [item, show] : *static_cast<Cuts *>(data))
							obs_sceneitem_set_visible(item, show);
					},
					&it.value());
			pending.clear();
		};
		track.send(elapsed, timeline, period);
		for (auto &l : layers)
			for (auto &it : l.items)
				require(obs_sceneitem_get_scene(it.ref) && !obs_source_removed(l.source),
					loc("再生対象が削除されました。「素材」でソースを選び直し、スクリプトの識別キーを更新してください。",
					    "The source was removed. Select it again in Assets and update its key in the script."));
		// Keep the previous transforms on screen until the new pass's first cues are applied.
		std::vector<obs_sceneitem_t *> deferred;
		auto commit = qScopeGuard([&] {
			for (auto item : deferred)
				obs_sceneitem_defer_update_end(item);
		});
		if (rewind) {
			pass = sample / period;
			bool startsWithScene = false;
			for (auto &e : timeline.events) {
				e.done = e.started = false;
				startsWithScene |= e.op == "scene" && e.t <= now;
			}
			for (auto layer = layers.begin(); layer != layers.end(); ++layer) {
				// Captions and the continuous audio track manage their own state across passes.
				if (layer.key() == "::audio" || layer.key() == captionKey)
					continue;
				auto &l = layer.value();
				if (!l.owned)
					l.restoreSource();
				else if (l.volumeChanged)
					obs_source_set_volume(l.source, l.volume);
				for (auto &it : l.items) {
					deferred.push_back(it.ref.Get());
					obs_sceneitem_defer_update_begin(it.ref);
					obs_sceneitem_set_info2(it.ref, &it.before);
					obs_sceneitem_set_transition(it.ref, it.visible, nullptr);
					pending[obs_sceneitem_get_scene(it.ref)].emplace_back(it.ref.Get(), it.visible);
				}
			}
			if (switched && !startsWithScene) {
				require(!obs_source_removed(original),
					loc("開始時のシーンが削除されました。シーンを選び直して再生してください。",
					    "The initial scene was removed. Select another scene and click Play."));
				obs_frontend_set_transition_duration(duration);
				obs_frontend_set_current_scene(original);
			}
		}
		for (auto &e : timeline.events) {
			if (e.done)
				continue;
			if (e.t > now)
				break;
			bool initial = !e.started;
			e.started = true;
			double p = e.dt ? std::min(1., (now - e.t) / e.dt) : 1.;
			e.done = p >= 1;
			if (e.ease == "smooth")
				p = p * p * (3 - 2 * p);
			else if (e.ease == "easeIn")
				p *= p;
			else if (e.ease == "easeOut")
				p = p * (2 - p);
			if (e.op == "scene") {
				flushCuts();
				auto &s = inv.scenes[e.key];
				require(!obs_source_removed(s),
					loc("切り替え先のシーンが削除されました。sceneに現在のシーン名を指定してください。",
					    "The destination scene was removed. Update scene() with an existing OBS scene name."));
				switched = true;
				obs_frontend_set_transition_duration(e.dt ? int(e.dt * 1000) : duration);
				obs_frontend_set_current_scene(s);
				e.done = true;
				continue;
			}
			if (track.voices.contains(e.key)) {
				if (e.op == "say") {
					auto t = now - e.t;
					if (t >= e.x && t < e.dt - e.y)
						caption = e.text;
				}
				continue;
			}
			auto &l = layers[e.key];
			auto src = l.source.Get();
			require(!obs_source_removed(src),
				loc("素材が削除されました。「素材」で対象を追加し直し、スクリプトの指定を確認してください。対象　",
				    "Asset removed. Add it again in Assets and check the script.\n") +
					e.key);
			if (e.op == "play") {
				l.played = true;
				obs_source_media_restart(src);
				continue;
			}
			if (e.op == "volume") {
				l.volumeChanged = true;
				obs_source_set_volume(src, float(e.x));
				continue;
			}
			if (e.op == "stop") {
				l.played = true;
				obs_source_media_stop(src);
				continue;
			}
			if (e.op == "text") {
				l.changedText = true;
				setText(src, e.text);
				continue;
			}
			// Hiding and showing in the same audio block can leave the media active.
			if (rewind && l.owned && e.op == "show" && kind(src) == "ffmpeg_source" &&
			    obs_source_active(src))
				obs_source_media_restart(src);
			if (e.dt && (e.op == "show" || e.op == "hide"))
				flushCuts();
			for (auto &it : l.items) {
				auto item = it.ref.Get();
				require(obs_sceneitem_get_scene(item),
					loc("シーン項目が削除されました。「OBSから選択」で選び直し、スクリプトの識別キーを更新してください。",
					    "The scene item was removed. Use Choose from OBS and update the key in the script."));
				if (e.op == "show" || e.op == "hide") {
					bool show = e.op == "show";
					OBSSourceAutoRelease fade =
						e.dt ? obs_source_create_private("fade_transition", nullptr, nullptr)
						     : nullptr;
					obs_sceneitem_set_transition(item, show, fade);
					obs_sceneitem_set_transition_duration(item, show, uint32_t(e.dt * 1000));
					if (!e.dt && (rewind || (l.owned && kind(src) == "image_source")))
						pending[obs_sceneitem_get_scene(item)].emplace_back(item, show);
					else
						obs_sceneitem_set_visible(item, show);
					e.done = true;
				} else if (e.op == "rotate") {
					if (initial)
						e.startX = obs_sceneitem_get_rot(item);
					obs_sceneitem_set_rot(item, float(e.startX + (e.x - e.startX) * p));
				} else {
					bool move = e.op == "move";
					vec2 xy{};
					if (initial) {
						if (move)
							obs_sceneitem_get_pos(item, &xy);
						else
							obs_sceneitem_get_scale(item, &xy);
						e.startX = xy.x;
						e.startY = xy.y;
					}
					xy.x = float(e.startX + (e.x - e.startX) * p);
					xy.y = float(e.startY + ((move ? e.y : e.x) - e.startY) * p);
					if (move)
						obs_sceneitem_set_pos(item, &xy);
					else
						obs_sceneitem_set_scale(item, &xy);
				}
			}
		}
		flushCuts();
		// OBS can render between two events at the same time. Publish only the final caption.
		bool existing = !captionKey.isEmpty() && layers.contains(captionKey);
		if (caption != displayed || (existing && displayed.isNull())) {
			if (style) {
				style->draw(caption, canvas);
			} else {
				auto &cap = layers[captionKey];
				cap.changedText = existing;
				setText(cap.source, caption);
			}
			displayed = caption.isEmpty() ? QStringLiteral("") : caption;
		}
		return now;
	}
};
} // namespace bc
