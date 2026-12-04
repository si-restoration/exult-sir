/*
Copyright (C) 2026 The Exult Team
This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.
This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
*/
#include "Speech.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

/*
 *  Renders test words through the pronunciation list and the macOS voice into WAV files, one per word,
 *  for tools/tts/speak-test.sh to play. It renders to a buffer, so nothing is audible until the script
 *  plays the files. The same code path as the game: Speech_text::clean with the list, the sentence
 *  renderer and the pacing.
 *
 *    speak_test OUT_DIR LEXICON [--patch FILE] [--voice ID] [--plain] [--sentence "Hark, {}."]
 *               [--guess] [--all] [--word W]...
 *
 *  Prints one line per file: file, word, spoken form, IPA (tab separated).
 */
namespace {
	std::string slurp(const std::string& path) {
		std::ifstream     in(path, std::ios::binary);
		std::stringstream ss;
		ss << in.rdbuf();
		return ss.str();
	}

	std::string lower(std::string s) {
		for (char& c : s) {
			c = char(std::tolower(static_cast<unsigned char>(c)));
		}
		return s;
	}
}    // namespace

int main(int argc, char** argv) {
	if (argc < 3) {
		std::fprintf(
				stderr, "usage: speak_test OUT_DIR LEXICON [--patch FILE] [--voice ID] [--plain] [--sentence T] [--guess] [--all] "
						"[--word W]...\n");
		return 2;
	}
	const std::string        out_dir = argv[1];
	const std::string        lexicon = slurp(argv[2]);
	std::string              patch;
	std::string              voice_id;
	std::string              sentence = "{}.";
	bool                     plain = false, guess = false, all = false;
	std::vector<std::string> words;
	for (int i = 3; i < argc; i++) {
		const std::string a = argv[i];
		if (a == "--patch" && i + 1 < argc) {
			patch = slurp(argv[++i]);
		} else if (a == "--voice" && i + 1 < argc) {
			voice_id = argv[++i];
		} else if (a == "--sentence" && i + 1 < argc) {
			sentence = argv[++i];
		} else if (a == "--word" && i + 1 < argc) {
			words.push_back(argv[++i]);
		} else if (a == "--plain") {
			plain = true;
		} else if (a == "--guess") {
			guess = true;
		} else if (a == "--all") {
			all = true;
		}
	}
	Speech_text::Pronounce list;
	list.parse(lexicon);
	if (!patch.empty()) {
		list.parse(patch);
	}
	if (all || guess) {    // The entries of the file, in its order; "(guess)" ones for --guess.
		std::istringstream in(lexicon);
		std::string        line;
		while (std::getline(in, line)) {
			const size_t eq = line.find('=');
			if (line.empty() || line[0] == '#' || eq == std::string::npos) {
				continue;
			}
			if (guess && line.find("(guess)") == std::string::npos) {
				continue;
			}
			std::string key = lower(line.substr(0, eq));
			key.erase(key.find_last_not_of(" \t") + 1);
			if (!key.empty() && key.back() == '.') {
				key.pop_back();    // An abbreviation entry: speak it as written ("dr").
			}
			words.push_back(key);
		}
	}
	auto backend = Make_system_speech_backend();
	if (!backend || !backend->available()) {
		std::fprintf(stderr, "speak_test: no system voice on this machine\n");
		return 1;
	}
	const auto voices = backend->voices();
	if (voice_id.empty()) {
		const int pick = Speech_pick_voice(voices, "en");
		if (pick >= 0) {
			voice_id = voices[size_t(pick)].id;
			std::fprintf(stderr, "voice: %s (%s)\n", voices[size_t(pick)].name.c_str(), voices[size_t(pick)].language.c_str());
		}
	}
	backend->warm_up(voice_id);
	for (int i = 0; i < 100; i++) {
		backend->pump();
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}
	Speech_renderer   renderer;
	std::atomic<bool> done{false};
	Speech_pcm        result;
	backend->set_done([&](uint64_t generation, const Speech_pcm& pcm, bool ok) {
		Speech_pcm line;
		if (renderer.on_done(generation, pcm, ok, *backend, line)) {
			result = std::move(line);
			done   = true;
		}
	});
	int      n   = 0;
	uint64_t gen = 0;
	for (const std::string& word : words) {
		std::string  text = sentence;
		const size_t at   = text.find("{}");
		if (at != std::string::npos) {
			text.replace(at, 2, word);
		}
		Speech_text::Options o;
		o.pronounce              = plain ? nullptr : &list;
		o.mark_phonemes          = backend->supports_ssml();
		const std::string marked = Speech_text::clean(text, o);
		if (marked.empty()) {
			continue;
		}
		const Speech_text::Pronounce::Entry* e = list.find(lower(word));
		Speech_request                       req;
		req.generation = ++gen;
		req.voice_id   = voice_id;
		req.language   = "en";
		done           = false;
		renderer.start(*backend, marked, req, Speech_pacing(), "en-GB");
		const auto t0 = std::chrono::steady_clock::now();
		while (!done && std::chrono::steady_clock::now() - t0 < std::chrono::seconds(15)) {
			backend->pump();
			std::this_thread::sleep_for(std::chrono::milliseconds(2));
		}
		if (!done || result.samples.empty()) {
			std::fprintf(stderr, "speak_test: nothing rendered for %s\n", word.c_str());
			continue;
		}
		char name[64];
		std::snprintf(name, sizeof name, "%04d.wav", ++n);
		const auto wav = Speech_to_wav(result);
		std::ofstream(out_dir + "/" + name, std::ios::binary)
				.write(reinterpret_cast<const char*>(wav.data()), std::streamsize(wav.size()));
		std::printf(
				"%s\t%s\t%s\t%s\n", name, word.c_str(), plain || !e ? word.c_str() : e->respelling.c_str(),
				plain || !e ? "" : e->ipa.c_str());
	}
	backend->set_done(nullptr);
	backend->stop();
	return 0;
}
