/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "common/config-manager.h"
#include "common/hashmap.h"
#include "common/str.h"
#include "common/tokenizer.h"
#include "audio/audiostream.h"
#include "audio/decoders/wave.h"
#include "mm/shared/xeen/sound.h"
#include "mm/xeen/xeen.h"
#include "mm/xeen/screen.h"
#include "mm/xeen/hires.h"

#include "common/file.h"
#include "audio/mixer.h"
#include "audio/decoders/raw.h"
#include "common/system.h"

#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#include "mm/xeen/stb_vorbis.h"

#define MINIMP3_IMPLEMENTATION
#define MINIMP3_NO_SIMD
#include "mm/xeen/minimp3.h"

namespace MM {
namespace Xeen {

/**
 * Plays an MP3 file that is held in memory, from the start again when it ends
 */
class LoopingMp3Stream : public Audio::AudioStream {
	Common::Array<byte> _data;
	mp3dec_t _dec;
	size_t _pos;
	int _channels, _rate;
	mp3d_sample_t _pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
	int _have, _used;
	bool _ok;

	void restart() {
		mp3dec_init(&_dec);
		_pos = 0;
		_have = _used = 0;
	}

	// Decodes the next frame into _pcm. Returns false at the end of the data
	bool nextFrame() {
		while (_pos < _data.size()) {
			mp3dec_frame_info_t info;
			const int samples = mp3dec_decode_frame(&_dec, &_data[_pos], (int)(_data.size() - _pos), _pcm, &info);
			if (info.frame_bytes <= 0) {
				_pos = _data.size();
				break;
			}
			_pos += info.frame_bytes;
			if (samples > 0) {
				_have = samples * info.channels;
				_used = 0;
				return true;
			}
		}
		return false;
	}

public:
	LoopingMp3Stream(Common::SeekableReadStream *in) : _pos(0), _channels(2), _rate(44100), _have(0), _used(0), _ok(false) {
		_data.resize(in->size());
		if (!_data.empty() && in->read(&_data[0], _data.size()) == _data.size()) {
			restart();
			mp3dec_frame_info_t info;
			mp3d_sample_t tmp[MINIMP3_MAX_SAMPLES_PER_FRAME];
			size_t at = 0;
			// First frame that decodes gives the format
			for (int tries = 0; tries < 64 && at < _data.size(); ++tries) {
				const int samples = mp3dec_decode_frame(&_dec, &_data[at], (int)(_data.size() - at), tmp, &info);
				if (info.frame_bytes <= 0)
					break;
				at += info.frame_bytes;
				if (samples > 0) {
					_channels = info.channels;
					_rate = info.hz;
					_ok = true;
					break;
				}
			}
			restart();
		}
		delete in;
	}

	bool ok() const { return _ok; }
	bool isStereo() const override { return _channels == 2; }
	int getRate() const override { return _rate; }
	bool endOfData() const override { return !_ok; }
	bool endOfStream() const override { return !_ok; }

	int readBuffer(int16 *buffer, const int numSamples) override {
		int done = 0;
		int emptyRuns = 0;
		while (done < numSamples && _ok) {
			if (_used >= _have) {
				if (!nextFrame()) {
					if (++emptyRuns > 1)
						break;
					restart();	// loop
					continue;
				}
				emptyRuns = 0;
			}
			const int n = MIN(numSamples - done, _have - _used);
			memcpy(buffer + done, _pcm + _used, n * sizeof(int16));
			done += n;
			_used += n;
		}
		return done;
	}
};

namespace {

Common::HashMap<Common::String, Common::String> *g_songMap = nullptr;	// "side:name.m" -> file in music/
Common::HashMap<Common::String, Common::String> *g_sfxMap = nullptr;	// "SIDE:hex" -> file name in sfx/
bool g_mapsLoaded = false;

bool audioWanted() {
	if (!g_vm || !g_vm->_screen || !g_vm->_screen->isHires())
		return false;
	if (ConfMan.hasKey("xeen_new_audio") && !ConfMan.getBool("xeen_new_audio"))
		return false;
	return g_vm->_screen->hiArt().hasPack();
}

void loadMaps() {
	if (g_mapsLoaded)
		return;
	g_mapsLoaded = true;
	g_songMap = new Common::HashMap<Common::String, Common::String>();
	g_sfxMap = new Common::HashMap<Common::String, Common::String>();
	HiRes &art = g_vm->_screen->hiArt();
	Common::StringArray lines;
	if (art.readLines("music/songs.txt", lines)) {
		for (uint i = 0; i < lines.size(); ++i) {
			Common::String l = lines[i];
			if (l.empty() || l[0] == '#')
				continue;
			const char *sp = strchr(l.c_str(), ' ');
			if (!sp)
				continue;
			Common::String name(l.c_str(), sp - l.c_str()), file(sp + 1);
			name.toLowercase();
			file.trim();
			const int side = file.hasPrefix("DARK_") ? 1 : 0;
			(*g_songMap)[Common::String::format("%d:%s", side, name.c_str())] = file;
		}
	}
	lines.clear();
	if (art.readLines("sfx/INDEX.txt", lines)) {
		for (uint i = 0; i < lines.size(); ++i) {
			Common::String name, side, hex;
			const char *p = lines[i].c_str();
			if (!*p || *p == '#')
				continue;
			Common::StringTokenizer tok(lines[i], " ");
			name = tok.nextToken();
			side = tok.nextToken();
			hex = tok.nextToken();
			if (name.empty() || side.empty() || hex.empty())
				continue;
			hex.toLowercase();
			(*g_sfxMap)[side + ":" + hex] = name;
		}
	}
}

Common::SeekableReadStream *openPackFile(const Common::String &rel) {
	const Common::FSNode n = g_vm->_screen->hiArt().nodeFor(rel);
	if (!n.isReadable())
		return nullptr;
	return n.createReadStream();
}

Audio::AudioStream *wavStream(const Common::String &name) {
	Common::SeekableReadStream *in = openPackFile("sfx/" + name + ".wav");
	if (!in)
		return nullptr;
	return Audio::makeWAVStream(in, DisposeAfterUse::YES);
}

Audio::AudioStream *songHook(const Common::Path &path, int side) {
	if (!audioWanted())
		return nullptr;
	loadMaps();
	Common::String name = path.baseName();
	name.toLowercase();
	for (int k = 0; k < 2; ++k) {
		const int s = k ? 1 - side : side;
		Common::HashMap<Common::String, Common::String>::iterator it = g_songMap->find(Common::String::format("%d:%s", s, name.c_str()));
		if (it == g_songMap->end())
			continue;
		Common::SeekableReadStream *in = openPackFile("music/" + it->_value);
		if (!in)
			continue;
		LoopingMp3Stream *st = new LoopingMp3Stream(in);
		if (st->ok()) {
			return st;
		}
		delete st;
	}
	return nullptr;
}

Audio::AudioStream *sfxHook(uint offset, int side) {
	if (!audioWanted())
		return nullptr;
	loadMaps();
	const Common::String hex = Common::String::format("%04x", offset);
	static const char *SIDES[2] = { "XEEN", "DARK" };
	for (int k = 0; k < 2; ++k) {
		const int s = k ? 1 - side : side;
		Common::HashMap<Common::String, Common::String>::iterator it = g_sfxMap->find(Common::String(SIDES[s & 1]) + ":" + hex);
		if (it == g_sfxMap->end())
			continue;
		if (Audio::AudioStream *a = wavStream(it->_value)) {
			return a;
		}
	}
	return nullptr;
}

Audio::AudioStream *vocHook(const Common::Path &path, int side) {
	if (!audioWanted())
		return nullptr;
	Common::String name = path.baseName();
	name.toLowercase();
	if (name.hasSuffix(".voc"))
		name = Common::String(name.c_str(), name.size() - 4);
	if (side == 1) {
		if (Audio::AudioStream *a = wavStream(name + "_DARK"))
			return a;
	}
	return wavStream(name);
}


struct VoiceClip {
	Common::String _file;
	uint _start, _len;	// in CD frames (75 per second)
};
Common::HashMap<Common::String, VoiceClip> *g_voiceMap = nullptr;	// "side:map:x:y:line"

void loadVoiceMap() {
	if (g_voiceMap)
		return;
	g_voiceMap = new Common::HashMap<Common::String, VoiceClip>();
	Common::StringArray lines;
	if (!g_vm->_screen->hiArt().readLines("voice/INDEX.txt", lines))
		return;
	for (uint i = 0; i < lines.size(); ++i) {
		if (lines[i].empty() || lines[i][0] == '#')
			continue;
		// file side mapN x y lineN start end track
		Common::StringTokenizer tok(lines[i], " ");
		Common::String file = tok.nextToken(), side = tok.nextToken(), map = tok.nextToken(),
			x = tok.nextToken(), y = tok.nextToken(), line = tok.nextToken(),
			start = tok.nextToken(), end = tok.nextToken();
		if (end.empty() || !map.hasPrefix("map") || !line.hasPrefix("line"))
			continue;
		const double s0 = atof(start.c_str()), s1 = atof(end.c_str());
		if (s1 <= s0)
			continue;
		VoiceClip c;
		c._file = file;
		c._start = (uint)(s0 * 75 + 0.5);
		c._len = (uint)((s1 - s0) * 75 + 0.5);
		const Common::String key = Common::String::format("%d:%s:%s:%s:%s", side == "d" ? 1 : 0,
			map.c_str() + 3, x.c_str(), y.c_str(), line.c_str() + 4);
		if (!g_voiceMap->contains(key))
			(*g_voiceMap)[key] = c;
	}
}

Audio::SoundHandle g_voiceHandle;

/** Plays a slice (CD frames) of a recording file such as xeen04.ogg */
bool playRecording(const Common::String &name, uint start, uint length) {
	Common::File f;
	if (!f.open(Common::Path("MUSIC").appendComponent(name)) && !f.open(Common::Path(name)))
		return false;
	int64 size = f.size();
	byte *data = (byte *)malloc(size);
	if (!data || f.read(data, size) != (uint32)size) {
		free(data);
		return false;
	}
	int err = 0;
	stb_vorbis *v = stb_vorbis_open_memory(data, (int)size, &err, nullptr);
	if (!v) {
		free(data);
		return false;
	}
	stb_vorbis_info info = stb_vorbis_get_info(v);
	int ch = info.channels, rate = info.sample_rate;
	uint startSample = (uint)((uint64)start * rate / 75);
	uint count = (uint)((uint64)length * rate / 75);
	bool ok = ch >= 1 && ch <= 2 && stb_vorbis_seek(v, startSample);
	int16 *pcm = nullptr;
	uint got = 0;
	if (ok) {
		pcm = (int16 *)malloc((size_t)count * ch * sizeof(int16));
		ok = pcm != nullptr;
	}
	while (ok && got < count) {
		int n = stb_vorbis_get_samples_short_interleaved(v, ch, pcm + (size_t)got * ch, (int)((count - got) * ch));
		if (n <= 0)
			break;
		got += n;
	}
	stb_vorbis_close(v);
	free(data);
	if (!ok || !got) {
		free(pcm);
		return false;
	}
	Audio::Mixer *mixer = g_system->getMixer();
	mixer->stopHandle(g_voiceHandle);
	byte flags = Audio::FLAG_16BITS | Audio::FLAG_LITTLE_ENDIAN | (ch == 2 ? Audio::FLAG_STEREO : 0);
	Audio::AudioStream *as = Audio::makeRawStream((const byte *)pcm, (int)(got * ch * sizeof(int16)),
		rate, flags, DisposeAfterUse::YES);
	mixer->playStream(Audio::Mixer::kSpeechSoundType, &g_voiceHandle, as);
	return true;
}

/** Event opcode 60 (CD play) and, with length 0, "stop the voice" */
bool cdHook(int track, int start, int length) {
	if (track < 1 || length <= 0) {
		if (g_system->getMixer()->isSoundHandleActive(g_voiceHandle))
			g_system->getMixer()->stopHandle(g_voiceHandle);
		return false;
	}
	if (!audioWanted() || track > 60)
		return false;
	return playRecording(Common::String::format("xeen%02d.ogg", track), start, length);
}

/** The recorded voice of a map event (conversations), from voice/INDEX.txt */
void eventVoiceHook(int side, int mapId, int x, int y, int line) {
	if (!audioWanted())
		return;
	loadVoiceMap();
	const Common::String key = Common::String::format("%d:%d:%d:%d:%d", side, mapId, x, y, line);
	if (!g_voiceMap->contains(key))
		return;
	const VoiceClip &c = (*g_voiceMap)[key];
	playRecording(c._file, c._start, c._len);
}

} // End of anonymous namespace

void installAudioHooks() {
	Shared::Xeen::g_cdPlayHook = cdHook;
	Shared::Xeen::g_eventVoiceHook = eventVoiceHook;
	Shared::Xeen::g_songStreamHook = songHook;
	Shared::Xeen::g_sfxStreamHook = sfxHook;
	Shared::Xeen::g_vocStreamHook = vocHook;
}

} // End of namespace Xeen
} // End of namespace MM
