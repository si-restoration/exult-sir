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

#include <cctype>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <thread>

/*
 *  Test backend: "renders" a tone on its own thread, so the mixer path and
 *  the stale-buffer rules run without a real voice. It paces like the real
 *  voice measured on macOS (Premium en-GB): 40 ms of tone per letter or digit,
 *  15 ms between words, a 390 ms silence at a comma, semicolon or colon, a
 *  260 ms one at a full stop, "!" or "?", 30 ms of silence at the end; at most
 *  20 s. The tests use it to check the pauses of Speech_renderer.
 */
namespace {
	class Fake_backend : public Speech_backend {
	public:
		Fake_backend()
				: worker([this] {
					  run();
				  }) {}

		~Fake_backend() override {
			{
				const std::lock_guard<std::mutex> lock(m);
				quit = true;
			}
			cv.notify_all();
			worker.join();
		}

		const char* name() const override {
			return "fake";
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

		std::vector<Speech_voice> voices() const override {
			return {
					{ "fake.low",  "Fake low", "en", 0, false, 1},
                    {"fake.high", "Fake high", "en", 0, false, 2}
            };
		}

		void speak(const std::string& utf8, const Speech_request& req) override {
			{
				const std::lock_guard<std::mutex> lock(m);
				text    = utf8;
				request = req;
				pending = true;
				working = true;
			}
			cv.notify_all();
		}

		void stop() override {
			const std::lock_guard<std::mutex> lock(m);
			pending = false;
			cancel++;
		}

		bool busy() const override {
			const std::lock_guard<std::mutex> lock(m);
			return working;
		}

	private:
		void run() {
			std::unique_lock<std::mutex> lock(m);
			while (!quit) {
				cv.wait(lock, [this] {
					return quit || pending;
				});
				if (quit) {
					break;
				}
				const std::string    line = text;
				const Speech_request req  = request;
				const unsigned       mark = cancel;
				pending                   = false;
				lock.unlock();
				Speech_pcm   pcm;
				const double hz   = req.voice_id == "fake.high" ? 660.0 : 440.0;
				auto         tone = [&](int ms) {
                    const size_t n = size_t(ms) * 22050 / 1000;
                    for (size_t k = 0; k < n; k++) {
                        pcm.samples.push_back(
                                int16_t(6000.0 * std::sin(2.0 * 3.14159265358979 * hz * double(pcm.samples.size()) / 22050.0)));
                    }
				};
				auto silence = [&](int ms) {
					pcm.samples.insert(pcm.samples.end(), size_t(ms) * 22050 / 1000, int16_t(0));
				};
				for (const char c : line) {
					if (pcm.samples.size() > 20 * 22050) {
						break;
					}
					if (std::isalnum(static_cast<unsigned char>(c)) || static_cast<unsigned char>(c) >= 0x80) {
						tone(40);
					} else if (c == ',' || c == ';' || c == ':') {
						silence(390);
					} else if (c == '.' || c == '!' || c == '?') {
						silence(260);
					} else if (c == ' ') {
						silence(15);
					}
				}
				silence(30);
				lock.lock();
				const bool wanted = mark == cancel && !pending;
				lock.unlock();
				if (wanted) {
					deliver(req.generation, pcm, true);
				}
				lock.lock();
				if (!pending) {
					working = false;
				}
			}
		}

		mutable std::mutex      m;
		std::condition_variable cv;
		std::string             text;
		Speech_request          request;
		bool                    pending = false;
		bool                    working = false;
		bool                    quit    = false;
		unsigned                cancel  = 0;
		std::thread             worker;
	};
}    // namespace

std::unique_ptr<Speech_backend> Make_fake_speech_backend() {
	return std::make_unique<Fake_backend>();
}
