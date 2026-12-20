#pragma once
#include "script.hpp"
#include <obs.hpp>
#include <util/platform.h>
#include <util/util_uint64.h>
extern "C" {
#include <libavcodec/avcodec.h>
#include <libswresample/swresample.h>
}
namespace bc {
constexpr int rate = 48000;
using Samples = std::vector<float>;
template<typename T, void (*Release)(T **)> struct Resource {
	T *p = nullptr;
	~Resource() { Release(&p); }
};
inline Samples decode(const QString &path, const QString &name)
{
	Resource<AVFormatContext, avformat_close_input> file;
	auto fmt = av_find_input_format(path.endsWith(".wav") ? "wav" : "mp3");
	const QString why =
		loc("音声を再生できません。WAVまたはMP3で書き出し直し、プロジェクトのaudioフォルダーで差し替えてください。対象　",
		    "Cannot play this file. Export it as WAV or MP3 and replace it in the project's audio folder.\n") +
		name;
	require(fmt && avformat_open_input(&file.p, path.toUtf8(), fmt, nullptr) == 0 &&
			avformat_find_stream_info(file.p, nullptr) >= 0,
		why);
	const AVCodec *codec = nullptr;
	int index = av_find_best_stream(file.p, AVMEDIA_TYPE_AUDIO, -1, -1, &codec, 0);
	require(index >= 0 && codec, why);
	Resource<AVCodecContext, avcodec_free_context> ctx{avcodec_alloc_context3(codec)};
	require(ctx.p && avcodec_parameters_to_context(ctx.p, file.p->streams[index]->codecpar) == 0 &&
			avcodec_open2(ctx.p, codec, nullptr) >= 0,
		why);
	Resource<SwrContext, swr_free> swr;
	AVChannelLayout stereo = AV_CHANNEL_LAYOUT_STEREO;
	require(swr_alloc_set_opts2(&swr.p, &stereo, AV_SAMPLE_FMT_FLT, rate, &ctx.p->ch_layout, ctx.p->sample_fmt,
				    ctx.p->sample_rate, 0, nullptr) >= 0 &&
			swr_init(swr.p) >= 0,
		why);
	Resource<AVFrame, av_frame_free> frame{av_frame_alloc()};
	Resource<AVPacket, av_packet_free> pkt{av_packet_alloc()};
	require(frame.p && pkt.p, why);
	Samples pcm;
	auto convert = [&](const uint8_t **input, int n) {
		auto size = pcm.size();
		int bound = swr_get_out_samples(swr.p, n);
		require(bound >= 0, why);
		pcm.resize(size + 2ull * bound);
		uint8_t *dest = reinterpret_cast<uint8_t *>(pcm.data() + size);
		int used = swr_convert(swr.p, &dest, bound, input, n);
		require(used >= 0, why);
		pcm.resize(size + 2ull * used);
	};
	for (;;) {
		int result = av_read_frame(file.p, pkt.p);
		bool eof = result == AVERROR_EOF;
		require(result >= 0 || eof, why);
		if (eof || pkt.p->stream_index == index) {
			require(avcodec_send_packet(ctx.p, eof ? nullptr : pkt.p) >= 0, why);
			while ((result = avcodec_receive_frame(ctx.p, frame.p)) >= 0)
				convert(const_cast<const uint8_t **>(frame.p->extended_data), frame.p->nb_samples);
			require(result == AVERROR(EAGAIN) || result == AVERROR_EOF, why);
		}
		av_packet_unref(pkt.p);
		if (eof)
			break;
	}
	convert(nullptr, 0);
	require(!pcm.empty(), why);
	return pcm;
}
inline void registerTrack()
{
	obs_source_info info{};
	info.id = "broadcascript_track";
	info.type = OBS_SOURCE_TYPE_INPUT;
	info.output_flags = OBS_SOURCE_AUDIO | OBS_SOURCE_CAP_DISABLED;
	info.get_name = [](void *) {
		return "Broadcascript Audio";
	};
	info.create = [](obs_data_t *, obs_source_t *s) -> void * {
		return s;
	};
	info.destroy = [](void *) {
	};
	obs_register_source(&info);
}
struct Track {
	struct Voice {
		Samples pcm;
		int64_t start = -1;
		float gain = 1;
		bool loop = false;
	};
	QMap<QString, Voice> voices;
	OBSSourceAutoRelease src;
	uint64_t epoch = 0;
	int64_t frame = 0, cycleStart = 0;
	size_t next = 0;
	void prepare(Media &m)
	{
		for (auto i = m.files.cbegin(); i != m.files.cend(); ++i) {
			if (!i->duration)
				continue;
			auto &v = voices[i.key()];
			v.pcm = decode(i->path, i.key());
			m.lengths[i.key()] = v.pcm.size() / (2. * rate);
		}
		if (!voices.isEmpty()) {
			src = obs_source_create_private("broadcascript_track", "Broadcascript Audio", nullptr);
			require(src.Get() != nullptr,
				loc("音声出力を準備できません。OBSの音声設定を確認し、OBSを再起動してください。",
				    "Could not prepare audio output. Check the audio settings and restart OBS."));
		}
	}
	void send(double time, const Timeline &tl, int64_t period)
	{
		if (!src.Get())
			return;
		if (!epoch)
			epoch = os_gettime_ns();
		// All clips use the same sample clock, even across scene changes.
		while (frame < int64_t((time + 0.04) * rate)) {
			float out[960]{};
			for (int i = 0; i < 480; i++, frame++) {
				// A buffer can span two passes. Keep OBS timestamps continuous.
				if (period && frame - cycleStart == period) {
					cycleStart = frame;
					next = 0;
					for (auto &v : voices) {
						v.start = -1;
						v.gain = 1;
					}
				}
				while (next < tl.events.size() &&
				       llround(tl.events[next].t * rate) <= frame - cycleStart) {
					auto &e = tl.events[next++];
					auto it = voices.find(e.key);
					if (it == voices.end())
						continue;
					if (e.op == "play" || e.op == "say") {
						it->start = frame;
						it->loop = e.op == "play" && e.x != 0;
					}
					if (e.op == "stop")
						it->start = -1;
					if (e.op == "volume")
						it->gain = float(e.x);
				}
				for (auto &v : voices) {
					if (v.start < 0)
						continue;
					auto k = size_t(frame - v.start) * 2;
					if (v.loop)
						k %= v.pcm.size();
					if (k >= v.pcm.size()) {
						v.start = -1;
						continue;
					}
					out[2 * i] += v.pcm[k] * v.gain;
					out[2 * i + 1] += v.pcm[k + 1] * v.gain;
				}
			}
			obs_source_audio audio{};
			audio.frames = 480;
			audio.speakers = SPEAKERS_STEREO;
			audio.format = AUDIO_FORMAT_FLOAT;
			audio.samples_per_sec = rate;
			audio.data[0] = reinterpret_cast<const uint8_t *>(out);
			audio.timestamp = epoch + util_mul_div64(uint64_t(frame - 480), 1000000000ull, rate);
			obs_source_output_audio(src, &audio);
		}
	}
};
} // namespace bc
