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

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

/*
 *  Unit tests for the speech engine layer: text clean-up, the queue and
 *  the backend path with the fake backend. No engine, no audio device.
 *  Run by "make check".
 */
namespace {
	int checks = 0;
	int failed = 0;

	void expect(bool ok, const char* what, const std::string& got = std::string()) {
		checks++;
		if (!ok) {
			failed++;
			std::printf("FAIL %s%s%s\n", what, got.empty() ? "" : ": ", got.c_str());
		}
	}

	void expect_eq(const std::string& got, const std::string& want, const char* what) {
		checks++;
		if (got != want) {
			failed++;
			std::printf("FAIL %s: got \"%s\" want \"%s\"\n", what, got.c_str(), want.c_str());
		}
	}

	std::string spoken(const std::string& s, const Speech_text::Options& o = Speech_text::Options()) {
		return Speech_text::clean(s, o);
	}

	void test_formatting() {
		expect_eq(spoken("Hello,*  Avatar."), "Hello, Avatar.", "click marker dropped");
		expect_eq(spoken("One~~Two"), "One. Two", "page break is a pause");
		expect_eq(spoken("a\r\n\t\tb"), "a. b", "layout collapsed into one pause");
		expect_eq(spoken("a  \t b"), "a b", "spaces and tabs collapsed");
		expect_eq(spoken("@Yes?@ said ^iolo."), "\"Yes?\" said Iolo.", "quotes and ^ capital");
		expect_eq(spoken("  spaced   out  "), "spaced out", "trim and collapse");
		expect_eq(spoken(""), "", "empty");
		expect_eq(spoken("*~~ *"), "", "nothing speakable");
		expect_eq(spoken("a\x01z"), "az", "control char dropped");
		expect_eq(spoken(std::string("a\0b", 3)), "ab", "NUL dropped");
	}

	void test_names() {
		Speech_text::Options o;
		o.avatar_name = "Pat";
		expect_eq(spoken("Hail, <Avatar>! Welcome, <AVATAR>.", o), "Hail, Pat! Welcome, Pat.", "avatar name substituted");
		expect_eq(spoken("Hail, <avatar>!"), "Hail, !", "no name: placeholder dropped");
		expect_eq(spoken("The Avatar comes.", o), "The Avatar comes.", "plain word untouched");
		expect_eq(Speech_text::clean_name("<Avatar>", o), "Pat", "speaker label substituted");
	}

	void test_runes() {
		// Runic block U+16A0.. is "\xE1\x9A\xA0".
		expect_eq(spoken("\xE1\x9A\xA0\xE1\x9A\xA2 abc"), "abc", "runes dropped");
		expect_eq(spoken("\xE1\x9A\xA0\xE1\x9A\xA2"), "", "runes only: silent");
		expect_eq(spoken("\xEE\x80\x80 ok"), "ok", "private use dropped");
		Speech_text::Options o;
		o.rune_font = true;
		expect_eq(spoken("This is set in runes.", o), "", "rune font never spoken");
		expect(Speech_text::is_rune(0x16A0) && Speech_text::is_rune(0xE000) && !Speech_text::is_rune('a'), "is_rune");
	}

	void test_utf8() {
		expect_eq(spoken("caf\xC3\xA9"), "caf\xC3\xA9", "valid UTF-8 kept");
		expect_eq(spoken("caf\xE9"), "caf\xC3\xA9", "Latin-1 byte read as game byte");
		Speech_text::Options o;
		o.byte_to_utf8 = [](unsigned char c) {
			return c == 0xE9 ? std::string("e") : std::string();
		};
		expect_eq(spoken("caf\xE9", o), "cafe", "byte mapping used");
		expect_eq(spoken("a\xC3 b"), "a\xC3\x83 b", "truncated sequence read as bytes");
		expect_eq(spoken("\xC0\x80x"), "\xC3\x80x", "overlong form is not decoded as NUL");
		expect_eq(spoken("\xED\xA0\x80x"), "\xC3\xAD x", "surrogate is not decoded (bytes read as game bytes)");
	}

	void test_size() {
		std::string big;
		for (int i = 0; i < 100000; i++) {
			big += "word ";
		}
		Speech_text::Options o;
		o.max_bytes           = 1000;
		const std::string out = spoken(big, o);
		expect(out.size() <= 1000 && out.size() > 900, "cut at max_bytes", std::to_string(out.size()));
		expect(!out.empty() && out.back() != ' ', "cut at a word");
		const std::string mb = spoken(std::string(1 << 20, 'x'));
		expect(mb.size() <= 32768 && !mb.empty(), "1 MB with no spaces is capped", std::to_string(mb.size()));
		expect(spoken(std::string(1 << 20, '\xFF')).size() <= 65536, "1 MB of invalid bytes terminates");
	}

	// Pauses and old forms (James, 29 Nov: shaping matters for a natural voice).
	void test_shaping() {
		expect_eq(
				spoken("I could have sworn that we were flying..."), "I could have sworn that we were flying.",
				"ellipsis at the end is a full stop");
		expect_eq(
				spoken("Documents signed by\r\n\t\t...the traitor!"), "Documents signed by. the traitor!",
				"line break and ellipsis are one pause");
		expect_eq(spoken("Well\nmet"), "Well. met", "a line break after unfinished text is a pause");
		expect_eq(spoken("Well,\nmet"), "Well, met", "no pause after a comma");
		expect_eq(spoken("Hail.~~Friend"), "Hail. Friend", "page break after a full stop");
		expect_eq(spoken("@Wait@~More"), "\"Wait\". More", "pause goes after a closing quote");
		expect_eq(spoken("So\xE2\x80\xA6 then"), "So. then", "U+2026 ellipsis");
		expect_eq(spoken("Why...?"), "Why.?", "ellipsis before punctuation");
		expect_eq(spoken("...and so"), "and so", "leading ellipsis dropped");
		expect_eq(spoken("Thou art, and 'tis thee."), "Thou art, and 'tis thee.", "old forms left alone");
		expect_eq(spoken("1.5 gold"), "1.5 gold", "a single dot is not a pause");
	}

	void test_pronounce() {
		Speech_text::Pronounce pr;
		const size_t n = pr.parse("# names\nIolo = Eye-oh-low\n  shamino=Shah-mee-no  \nbad line\ntwo words = x\n=empty\n");
		expect(n == 2, "two entries read", std::to_string(n));
		Speech_text::Options o;
		o.pronounce = &pr;
		expect_eq(
				spoken("Iolo and SHAMINO, Iolo's lute; Iolol.", o), "Eye-oh-low and Shah-mee-no, Eye-oh-low's lute; Iolol.",
				"whole words, any case");
		expect_eq(Speech_text::clean_name("Iolo", o), "Eye-oh-low", "names too");
		Speech_text::Pronounce none;
		expect(none.empty() && none.apply("Iolo") == "Iolo", "no file, no change");
	}

	void test_pick_voice() {
		std::vector<Speech_voice> v = {
				{   "us", "Samantha", "en-US", 0, false},
                {   "au",    "Karen", "en-AU", 0, false},
                {   "gb",   "Daniel", "en-GB", 0, false},
				{"bells",    "Bells", "en-GB", 2,  true},
                { "us-e",      "Ava", "en-US", 1, false},
                {   "fr",   "Thomas", "fr-FR", 2, false},
				{   "ca",   "Amelie", "fr-CA", 2, false},
                {  "enx",   "Enigma",   "eng", 2, false},
		};
		expect(Speech_pick_voice(v, "en") == 4, "enhanced beats standard; novelty and 'eng' skipped",
			   std::to_string(Speech_pick_voice(v, "en")));
		v[4].quality = 0;
		expect(Speech_pick_voice(v, "en") == 2, "same quality: en-GB first");
		v.erase(v.begin() + 2);
		expect(Speech_pick_voice(v, "en") == 1, "then en-AU");
		v.push_back({"au-p", "Lee", "en-AU", 2, false});
		expect(Speech_pick_voice(v, "en") == int(v.size()) - 1, "premium wins");
		expect(Speech_pick_voice(v, "fr") == 4, "French: own country first");
		expect(Speech_pick_voice(v, "de") == -1, "no voice for the language");
		expect(std::string(Speech_quality_name(2)) == "Premium" && std::string(Speech_quality_name(0)) == "Standard", "names");
	}

	void test_wav_read() {
		Speech_pcm a;
		a.samples  = {1, -1, 300, -300, 0, 32767};
		a.rate     = 16000;
		a.channels = 2;
		Speech_pcm b;
		expect(Speech_from_wav(Speech_to_wav(a), b) && b.samples == a.samples && b.rate == 16000 && b.channels == 2,
			   "wav round trip");
		std::vector<uint8_t> streamed = Speech_to_wav(a);
		streamed[40] = streamed[41] = streamed[42] = streamed[43] = 0xFF;    // Length unknown (a pipe).
		Speech_pcm c;
		expect(Speech_from_wav(streamed, c) && c.samples == a.samples, "streamed wav (data length unknown)");
		std::vector<uint8_t> junk = {'R', 'I', 'F', 'F', 0, 0};
		expect(!Speech_from_wav(junk, c), "short file is not a wav");
		expect(!Speech_from_wav(std::vector<uint8_t>(100, 0), c), "zeros are not a wav");
	}
#ifndef _WIN32
	// The command backend with "cat": the text comes back as raw PCM.
	void test_command() {
		expect(Make_command_speech_backend("", 22050) == nullptr, "no command, no backend");
		auto be = Make_command_speech_backend("cat", 11025);
		expect(be && be->available() && be->renders_to_buffer(), "command backend");
		std::atomic<int> got{0};
		Speech_pcm       result;
		std::mutex       rm;
		be->set_done([&](uint64_t g, const Speech_pcm& pcm, bool ok) {
			const std::lock_guard<std::mutex> lock(rm);
			if (ok && g == 7) {
				result = pcm;
			}
			got++;
		});
		Speech_request req;
		req.generation = 7;
		be->speak("AABB", req);    // 0x4141 0x4242.
		for (int i = 0; i < 300 && got == 0; i++) {
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}
		{
			const std::lock_guard<std::mutex> lock(rm);
			expect(got == 1 && result.samples.size() == 2 && result.samples[0] == 0x4141 && result.samples[1] == 0x4242
						   && result.rate == 11025,
				   "stdin text, stdout raw PCM", std::to_string(result.samples.size()));
		}
		auto             bad = Make_command_speech_backend("exit 3", 22050);
		std::atomic<int> fails{0};
		bad->set_done([&](uint64_t, const Speech_pcm&, bool ok) {
			fails += ok ? 0 : 1;
		});
		bad->speak("x", req);
		for (int i = 0; i < 300 && fails == 0; i++) {
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}
		expect(fails == 1, "a failing command reports a failure");
		be->set_done(nullptr);
		bad->set_done(nullptr);
	}
#endif
	void test_queue() {
		Speech_queue       q;
		Speech_queue::Line a;
		Speech_queue::Line b;
		expect(!q.submit("", Speech_kind::conversation, "Iolo", a), "empty text not queued");
		expect(q.submit("Welcome.", Speech_kind::conversation, "Iolo", a), "first line");
		expect_eq(a.text, "Iolo. Welcome.", "name on the first line");
		expect(q.is_current(a.generation) && q.active(), "line is current");
		expect(q.submit("Come in.", Speech_kind::conversation, "Iolo", b), "second line");
		expect_eq(b.text, "Come in.", "no name when the speaker is the same");
		expect(!q.is_current(a.generation) && q.is_current(b.generation), "a new line makes the old one stale");
		Speech_queue::Line c;
		q.submit("Hm.", Speech_kind::conversation, "Shamino", c);
		expect_eq(c.text, "Shamino. Hm.", "name when the speaker changes");
		q.submit("Back.", Speech_kind::conversation, "Iolo", c);
		expect_eq(c.text, "Iolo. Back.", "name when the speaker changes back");
		Speech_queue::Line d;
		q.submit("Name?", Speech_kind::choice, "Pat", d);
		expect_eq(d.text, "Name?", "a choice is never prefixed");
		q.submit("Again.", Speech_kind::conversation, "Iolo", d);
		expect_eq(d.text, "Again.", "a choice does not change the speaker");
		q.stop();
		expect(!q.active() && !q.is_current(d.generation), "stop makes the line stale");
		Speech_queue::Line last;
		expect(q.last(last) && last.text == "Again.", "last line kept for a repeat");
		q.reset();
		expect(!q.last(last), "reset forgets the last line");
		q.submit("Hello.", Speech_kind::conversation, "Iolo", d);
		expect_eq(d.text, "Iolo. Hello.", "name again after reset");
		q.set_speaker_names(false);
		q.reset();
		q.submit("Hello.", Speech_kind::conversation, "Iolo", d);
		expect_eq(d.text, "Hello.", "names off");
		q.submit("", Speech_kind::conversation, "", d);
	}

	// The Avatar gets another voice than the narrator, of the Avatar's gender when there is one.
	void test_avatar_voice() {
		const std::vector<Speech_voice> v = {
				{"m1", "M1", "en-GB", 2, false, 1},
				{"f1", "F1", "en-GB", 2, false, 2},
				{"u1", "U1", "en-GB", 2, false, 0},
				{"m2", "M2", "en-US", 0, false, 1}
        };
		const int narrator = Speech_pick_voice(v, "en");
		expect(narrator >= 0, "a narrator voice");
		const std::string nid = v[size_t(narrator)].id;
		int               m   = Speech_pick_avatar_voice(v, "en", nid, false);
		int               f   = Speech_pick_avatar_voice(v, "en", nid, true);
		expect(m >= 0 && v[size_t(m)].id != nid && v[size_t(m)].gender == 1, "male Avatar: another male voice");
		expect(f >= 0 && v[size_t(f)].id != nid && v[size_t(f)].gender == 2, "female Avatar: a female voice");
		const std::vector<Speech_voice> one = {
				{"only", "Only", "en", 0, false, 1}
        };
		expect(Speech_pick_avatar_voice(one, "en", "only", false) == -1, "one voice: none to pick");
	}

	void test_wav() {
		Speech_pcm pcm;
		expect(Speech_to_wav(pcm).empty(), "no samples, no wav");
		pcm.samples    = {0, 1, -2, 0x1234};
		pcm.rate       = 22050;
		const auto wav = Speech_to_wav(pcm);
		expect(wav.size() == 44 + 8, "wav size", std::to_string(wav.size()));
		expect(std::string(wav.begin(), wav.begin() + 4) == "RIFF" && std::string(wav.begin() + 8, wav.begin() + 12) == "WAVE",
			   "wav tags");
		expect(wav[22] == 1 && wav[24] == 0x22 && wav[25] == 0x56, "mono at 22050");
		expect(wav[44 + 6] == 0x34 && wav[44 + 7] == 0x12, "little endian samples");
		expect(wav[44 + 4] == 0xFE && wav[44 + 5] == 0xFF, "negative sample");
	}

	// Lengths in ms of the silences (|sample| < 100) at least min_ms long inside the PCM, not counting its ends.
	std::vector<int> silent_runs(const Speech_pcm& p, int min_ms) {
		std::vector<int> runs;
		size_t           run   = 0;
		bool             heard = false;
		auto             flush = [&](bool inside) {
            const int ms = int(run * 1000 / size_t(p.rate));
            if (inside && heard && ms >= min_ms) {
                runs.push_back(ms);
            }
            run = 0;
		};
		for (const int16_t v : p.samples) {
			if (v > -100 && v < 100) {
				run++;
			} else {
				flush(true);
				heard = true;
			}
		}
		return runs;
	}

	// Render a marked line through the renderer on the fake backend (its own thread) and wait for the whole line.
	bool render_fake(const std::string& text, const Speech_pacing& pacing, Speech_pcm& out) {
		auto             be = Make_fake_speech_backend();
		Speech_renderer  r;
		std::atomic<int> done{0};
		Speech_pcm       result;
		std::mutex       m;
		be->set_done([&](uint64_t g, const Speech_pcm& pcm, bool ok) {
			Speech_pcm line;
			if (r.on_done(g, pcm, ok, *be, line)) {
				const std::lock_guard<std::mutex> lock(m);
				result = std::move(line);
				done++;
			}
		});
		Speech_request req;
		req.generation = 7;
		r.start(*be, text, req, pacing, "en");
		for (int i = 0; i < 500 && done == 0; i++) {
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}
		be->set_done(nullptr);
		be.reset();
		const std::lock_guard<std::mutex> lock(m);
		out = std::move(result);
		return done == 1;
	}

	// The lexicon: apostrophe words, possessives, abbreviations, overrides, IPA marks.
	void test_lexicon() {
		Speech_text::Pronounce pr;
		const size_t           n = pr.parse("dost = dust\n'tis = tiss\no'er = oh air\nthou'rt = thou art\ndr. = Doctor\n"
													  "iolo = ipa:aɪˈoʊloʊ | eye oh low\nshamino = shah mee no\nshamino = sha-mee-no\nbad key! = x\n");
		expect(n == 8, "lexicon entries read", std::to_string(n));
		expect(pr.size() == 7, "a later entry replaces an earlier one", std::to_string(pr.size()));
		expect_eq(pr.apply("Thou dost love."), "Thou dust love.", "archaic verb form");
		expect_eq(
				pr.apply("'Tis well, o'er the sea; thou'rt here."), "tiss well, oh air the sea; thou art here.",
				"apostrophe words");
		expect_eq(pr.apply("He said 'dost' twice."), "He said 'dust' twice.", "a quote mark is not part of the word");
		expect_eq(pr.apply("Shamino's blade."), "sha-mee-no's blade.", "possessive kept; the later entry is used");
		expect_eq(
				pr.apply("Dr. Smith, Drake and dr"), "Doctor Smith, Drake and dr",
				"an abbreviation takes its full stop only with it");
		expect_eq(pr.apply("Iolo sings"), "eye oh low sings", "without marks the respelling is said");
		const std::string marked = pr.apply("Iolo sings. Iolo's lute.", true);
		expect(Speech_text::has_phonemes(marked) && marked.find("eye oh low") != std::string::npos, "IPA marked");
		expect_eq(Speech_text::plain(marked), "eye oh low sings. eye oh low's lute.", "plain drops the IPA, keeps the respelling");
		expect_eq(
				Speech_text::ssml(pr.apply("Iolo & <co>", true), "en-GB"),
				"<speak version=\"1.0\" xmlns=\"http://www.w3.org/2001/10/synthesis\" xml:lang=\"en-GB\">"
				"<phoneme alphabet=\"ipa\" ph=\"aɪˈoʊloʊ\">eye oh low</phoneme> &amp; &lt;co&gt;</speak>",
				"SSML phoneme element, escaped");
		// clean() applies it, and marks only when asked.
		Speech_text::Options o;
		o.pronounce = &pr;
		expect_eq(spoken("Iolo, thou dost.", o), "eye oh low, thou dust.", "clean applies the lexicon");
		o.mark_phonemes = true;
		expect(Speech_text::has_phonemes(spoken("Iolo", o)), "clean marks IPA when asked");
		// A bundled list and a patch list: the patch wins.
		Speech_text::Pronounce layered;
		layered.parse("gwenno = gwen oh\nbatlin = bat lin\n");
		layered.parse("gwenno = gwen no\n");
		expect_eq(layered.apply("Gwenno and Batlin"), "gwen no and bat lin", "the patch entry replaces the bundled one");
	}

	void test_sentences() {
		auto split = [](const std::string& s) {
			std::string out;
			for (const auto& p : Speech_text::split_sentences(s)) {
				out += (out.empty() ? "" : "|") + p;
			}
			return out;
		};
		expect_eq(
				split("Well met, friend. Thou art lost! Is it so?"), "Well met, friend.|Thou art lost!|Is it so?",
				"stop, bang and query");
		expect_eq(split("One... two. Three"), "One... two.|Three", "an ellipsis then a lower case word does not cut");
		expect_eq(split("\"Come here.\" He went."), "\"Come here.\"|He went.", "closing quote stays with its sentence");
		expect_eq(split("It cost 3.5 guilders. Fine."), "It cost 3.5 guilders.|Fine.", "no cut inside a number");
		expect_eq(split("Ask Mr. Brown later. Then go."), "Ask Mr. Brown later.|Then go.", "a title does not end a sentence");
		expect_eq(split("no stop at all"), "no stop at all", "one piece");
		expect_eq(split(""), "", "empty");
		const std::string ph = "A \x01"
							   "aɪ.oʊ\x02"
							   "x\x03 b. C.";
		expect_eq(
				split(ph),
				"A \x01"
				"aɪ.oʊ\x02"
				"x\x03 b.|C.",
				"a stop inside IPA is not a sentence end");
	}

	// The stutter fix: the voice pauses as long at a comma as at a full stop; a line keeps its pauses at
	// sentence ends only. Measured against the fake backend, which paces like the real voice.
	void test_pacing() {
		const std::string text = "Well met, friend. Thou art lost, and I know, truly. Hark!";
		Speech_pcm        smooth;
		Speech_pacing     pacing;    // 280 ms between sentences, 110 ms at a comma.
		expect(render_fake(text, pacing, smooth), "smooth line rendered");
		const auto sentence_ends = silent_runs(smooth, 200);
		expect(sentence_ends.size() == 2, "a pause at each of the two sentence ends only", std::to_string(sentence_ends.size()));
		for (const int ms : sentence_ends) {
			expect(ms >= 270 && ms <= 295, "sentence pause is 280 ms", std::to_string(ms));
		}
		const auto all = silent_runs(smooth, 60);
		expect(all.size() == 5, "three clause pauses and two sentence pauses", std::to_string(all.size()));
		for (const int ms : all) {
			expect(ms <= 295, "no pause longer than a sentence pause", std::to_string(ms));
		}
		// Rollback: pacing off leaves the voice's own pauses (390 ms at a comma).
		Speech_pcm raw;
		pacing.smooth = false;
		expect(render_fake(text, pacing, raw), "unpaced line rendered");
		int longest = 0;
		for (const int ms : silent_runs(raw, 60)) {
			longest = std::max(longest, ms);
		}
		expect(longest >= 385, "with pacing off a comma pause stays 390 ms", std::to_string(longest));
		expect(raw.samples.size() > smooth.samples.size(), "the paced line is shorter");
		// Pause lengths follow the settings.
		Speech_pcm    custom;
		Speech_pacing slow;
		slow.sentence_pause_ms = 500;
		slow.clause_pause_ms   = 200;
		expect(render_fake(text, slow, custom), "custom line rendered");
		const auto ends = silent_runs(custom, 300);
		expect(ends.size() == 2 && ends[0] >= 490 && ends[0] <= 515, "sentence pause follows the setting",
			   std::to_string(ends.size()));
		// Shaping alone: edges trimmed, short silences left, long ones cut.
		Speech_pcm raw2;
		raw2.samples.assign(2205, 0);                                  // 100 ms lead.
		raw2.samples.insert(raw2.samples.end(), 2205, 5000);           // sound
		raw2.samples.insert(raw2.samples.end(), 22050 * 4 / 10, 0);    // 400 ms: a clause pause.
		raw2.samples.insert(raw2.samples.end(), 2205, 5000);
		raw2.samples.insert(raw2.samples.end(), 22050 * 5 / 100, 0);    // 50 ms: a gap inside a word, kept.
		raw2.samples.insert(raw2.samples.end(), 2205, 5000);
		raw2.samples.insert(raw2.samples.end(), 4410, 0);    // 200 ms trail.
		const Speech_pcm shaped = Speech_shape_sentence(raw2, Speech_pacing());
		expect(shaped.samples.size() == 2205 + 2425 + 2205 + 1102 + 2205, "edges trimmed, 400 ms cut to 110, 50 ms kept",
			   std::to_string(shaped.samples.size()));
	}

	// A backend that answers at once, inside speak(), and keeps what it was asked.
	class Recording_backend : public Speech_backend {
	public:
		struct Call {
			std::string text;
			std::string ssml;
			std::string voice;
			float       pitch;
			uint64_t    generation;
		};

		bool              ssml_ok = true;
		std::vector<Call> calls;

		const char* name() const override {
			return "recording";
		}

		bool available() const override {
			return true;
		}

		bool renders_to_buffer() const override {
			return true;
		}

		bool cheap_restart() const override {
			return true;
		}

		bool supports_ssml() const override {
			return ssml_ok;
		}

		std::vector<Speech_voice> voices() const override {
			return {};
		}

		void speak(const std::string& utf8, const Speech_request& req) override {
			calls.push_back({utf8, req.ssml, req.voice_id, req.pitch, req.generation});
			Speech_pcm pcm;
			pcm.samples.assign(2205, 4000);
			deliver(req.generation, pcm, true);
		}

		void stop() override {}

		bool busy() const override {
			return false;
		}
	};

	void test_renderer() {
		Recording_backend be;
		Speech_renderer   r;
		Speech_pcm        out;
		bool              complete = false;
		be.set_done([&](uint64_t g, const Speech_pcm& pcm, bool ok) {
			if (r.on_done(g, pcm, ok, be, out)) {
				complete = true;
			}
		});
		Speech_text::Pronounce pr;
		pr.parse("iolo = ipa:aɪˈoʊloʊ | eye oh low\n");
		Speech_text::Options o;
		o.pronounce     = &pr;
		o.mark_phonemes = true;
		Speech_request req;
		req.generation = 5;
		req.voice_id   = "v1";
		req.pitch      = 0.9f;
		r.start(be, spoken("Iolo, come. Thou art here. Hark!", o), req, Speech_pacing(), "en-GB");
		expect(complete && !r.active(), "all sentences rendered inside speak() without a deadlock");
		expect(be.calls.size() == 3, "one request per sentence", std::to_string(be.calls.size()));
		if (be.calls.size() == 3) {
			expect_eq(be.calls[0].text, "eye oh low, come.", "plain text goes to the backend");
			expect(be.calls[0].ssml.find("<phoneme alphabet=\"ipa\" ph=\"aɪˈoʊloʊ\">") != std::string::npos,
				   "SSML for a sentence with IPA");
			expect(be.calls[1].ssml.empty() && be.calls[2].ssml.empty(), "plain sentences stay plain");
			expect(be.calls[1].voice == "v1" && be.calls[2].pitch == 0.9f && be.calls[2].generation == 5,
				   "voice, pitch, generation kept");
		}
		// Whole sentences of 2205 samples, two pauses of 280 ms between three sentences.
		expect(out.samples.size() == 3 * 2205 + 2 * (22050 * 280 / 1000), "joined with the sentence pauses",
			   std::to_string(out.samples.size()));
		// A backend without SSML gets the respelling as plain text.
		be.calls.clear();
		be.ssml_ok = false;
		complete   = false;
		r.start(be, spoken("Iolo.", o), req, Speech_pacing(), "en");
		expect(complete && be.calls.size() == 1 && be.calls[0].ssml.empty() && be.calls[0].text == "eye oh low.",
			   "no SSML: respelling");
		// A generation that is not the line's is ignored.
		Speech_pcm ignored;
		expect(!r.on_done(99, out, true, be, ignored) && ignored.samples.empty(), "a stale generation is ignored");
		// Cancel: nothing more is asked.
		be.calls.clear();

		struct Silent_backend : Recording_backend {
			void speak(const std::string& utf8, const Speech_request& req) override {
				calls.push_back({utf8, req.ssml, req.voice_id, req.pitch, req.generation});
			}
		} quiet;

		r.start(quiet, "One. Two. Three.", req, Speech_pacing(), "en");
		r.cancel();
		Speech_pcm       late;
		const Speech_pcm one(Speech_pcm{std::vector<int16_t>(100, 3000), 22050, 1});
		expect(!r.on_done(5, one, true, quiet, late) && quiet.calls.size() == 1 && !r.active(),
			   "cancelled: no further sentence asked");

		// A failed sentence is skipped, the rest still plays.
		struct Failing_backend : Recording_backend {
			void speak(const std::string& utf8, const Speech_request& req) override {
				calls.push_back({utf8, req.ssml, req.voice_id, req.pitch, req.generation});
				Speech_pcm pcm;
				pcm.samples.assign(2205, 4000);
				deliver(req.generation, pcm, calls.size() != 2);
			}
		} failing;

		Speech_pcm joined;
		bool       finished = false;
		failing.set_done([&](uint64_t g, const Speech_pcm& pcm, bool ok) {
			if (r.on_done(g, pcm, ok, failing, joined)) {
				finished = true;
			}
		});
		r.start(failing, "One. Two. Three.", req, Speech_pacing(), "en");
		expect(finished && joined.samples.size() == 2 * 2205 + 22050 * 280 / 1000, "a sentence that fails is skipped",
			   std::to_string(joined.samples.size()));
		be.set_done(nullptr);
		quiet.set_done(nullptr);
		failing.set_done(nullptr);
	}

	// The Avatar's answer stays in the Avatar's voice, the NPC's lines in the narrator's.
	void test_voice_for() {
		const std::vector<Speech_voice> v = {
				{"narr",  "Jamie", "en-GB", 2, false, 1},
				{ "fem", "Serena", "en-GB", 2, false, 2},
				{"male", "Daniel", "en-GB", 1, false, 1},
		};
		auto npc = Speech_voice_for(Speech_kind::conversation, v, "en", "narr", "", true);
		expect(npc.voice_id == "narr" && npc.pitch == 1.0f, "the NPC is the narrator");
		auto choice = Speech_voice_for(Speech_kind::choice, v, "en", "narr", "", true);
		expect(choice.voice_id == "narr", "other kinds are the narrator");
		auto fem = Speech_voice_for(Speech_kind::avatar, v, "en", "narr", "", true);
		expect(fem.voice_id == "fem" && fem.pitch == 1.0f, "a female Avatar: another voice of her sex", fem.voice_id);
		auto male = Speech_voice_for(Speech_kind::avatar, v, "en", "narr", "", false);
		expect(male.voice_id == "male", "a male Avatar: the best other male voice", male.voice_id);
		auto set = Speech_voice_for(Speech_kind::avatar, v, "en", "narr", "male", true);
		expect(set.voice_id == "male", "the configured Avatar voice wins");
		auto only = Speech_voice_for(Speech_kind::avatar, {v[0]}, "en", "narr", "auto", true);
		expect(only.voice_id == "narr" && only.pitch > 1.0f, "one voice installed: the same voice, pitched");
		auto only_m = Speech_voice_for(Speech_kind::avatar, {v[0]}, "en", "narr", "", false);
		expect(only_m.pitch < 1.0f, "one voice installed, male: lower");
	}

	// The lexicon the Edition ships (data/tts_pronounce.txt, passed as argv[1] when given).
	void test_shipped_lexicon(const char* path) {
		if (!path) {
			return;
		}
		std::FILE* f = std::fopen(path, "rb");
		expect(f != nullptr, "the shipped lexicon opens", path);
		if (!f) {
			return;
		}
		std::string text;
		char        buf[4096];
		size_t      got;
		while ((got = std::fread(buf, 1, sizeof buf, f)) > 0) {
			text.append(buf, got);
		}
		std::fclose(f);
		Speech_text::Pronounce pr;
		const size_t           n = pr.parse(text);
		expect(n >= 400, "the shipped lexicon has its words", std::to_string(n));
		size_t lines = 0;
		for (size_t at = 0; at < text.size();) {
			size_t end             = text.find('\n', at);
			end                    = end == std::string::npos ? text.size() : end;
			const std::string line = text.substr(at, end - at);
			at                     = end + 1;
			if (!line.empty() && line[0] != '#' && line.find('=') != std::string::npos) {
				lines++;
			}
		}
		expect(lines >= n, "no entry line is lost", std::to_string(lines) + " lines, " + std::to_string(n) + " read");
		for (const auto& [word, e] : pr.entries()) {
			expect(!e.respelling.empty(), "every entry has something to say", word);
		}
		// The names of the game that must not be left alone.
		for (const char* w :
			 {"iolo", "shamino", "dupre", "gwenno", "batlin", "kylista", "dost", "doth", "hast", "'tis", "mayest", "thee"}) {
			expect(pr.find(w) != nullptr, "the lexicon has", w);
		}
	}

	// The fake backend renders on its thread; the queue drops what went stale.
	void test_backend() {
		auto be = Make_fake_speech_backend();
		expect(be && be->available() && be->renders_to_buffer() && !be->voices().empty(), "fake backend");
		Speech_queue          q;
		std::atomic<int>      played{0};
		std::atomic<int>      dropped{0};
		std::atomic<uint64_t> last_played{0};
		be->set_done([&](uint64_t g, const Speech_pcm& pcm, bool ok) {
			if (q.is_current(g) && ok && !pcm.samples.empty()) {
				last_played = g;
				played++;
			} else {
				dropped++;
			}
		});
		Speech_queue::Line line;
		q.submit("short one", Speech_kind::conversation, "", line);
		Speech_request req;
		req.generation = line.generation;
		be->speak(line.text, req);
		for (int i = 0; i < 200 && played == 0; i++) {
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}
		expect(played == 1 && last_played == line.generation, "a line is rendered and delivered");
		for (int i = 0; i < 200 && be->busy(); i++) {
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}
		expect(!be->busy(), "backend idle after the line");
		// A stop before delivery: nothing is played for the stopped line.
		played = 0;
		for (int round = 0; round < 20; round++) {
			q.submit("this line will be stopped", Speech_kind::conversation, "", line);
			req.generation = line.generation;
			be->speak(line.text, req);
			q.stop();
			be->stop();
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(200));
		expect(played == 0, "stopped lines are never played", std::to_string(played.load()));
		// Many lines in a row: only the last one can play.
		played = 0;
		for (int round = 0; round < 50; round++) {
			q.submit("page " + std::to_string(round), Speech_kind::conversation, "", line);
			req.generation = line.generation;
			be->speak(line.text, req);
		}
		for (int i = 0; i < 300 && played == 0; i++) {
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}
		expect(played == 1 && last_played == line.generation, "only the newest of many lines plays", std::to_string(played.load()));
		be->set_done(nullptr);
		be.reset();    // Joins the worker; must not hang.
	}
}    // namespace

int main() {
	try {
		test_formatting();
		test_names();
		test_runes();
		test_utf8();
		test_size();
		test_shaping();
		test_pronounce();
		test_lexicon();
		test_sentences();
		test_pacing();
		test_renderer();
		test_voice_for();
#ifdef TTS_LEXICON_PATH
		test_shipped_lexicon(TTS_LEXICON_PATH);
#endif
		test_pick_voice();
		test_wav_read();
#ifndef _WIN32
		test_command();
#endif
		test_queue();
		test_avatar_voice();
		test_wav();
		test_backend();
	} catch (...) {
		std::printf("speech_test: exception\n");
		return 2;
	}
	std::printf("speech_test: %d checks, %d failed\n", checks, failed);
	return failed ? 1 : 0;
}
