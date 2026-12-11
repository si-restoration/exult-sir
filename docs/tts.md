# Read Aloud (Text to Speech)

Exult can read the story text of conversations aloud with a voice from your system or from a voice program you choose. It is off unless you turn it on. With it off the game behaves exactly as without the feature: no voice engine is created, no library is loaded and no thread is started.

This first part reads **conversations** in the Enhanced and Modern conversation styles (the themed conversation panel, see [modern_dialogue.md](modern_dialogue.md)). Books, scrolls, signs and the Classic conversation style follow later (see [Known limits](#known-limits)).

## Credit

The idea and the approach come from zirize's read-aloud patch for Exult (exult discussion #1074, repository `zirize/exult-tts`): speak each conversation page when it is shown, say the speaker's name only on the first page after the speaker changes, strip the game's markup, stop on the next page or when the window closes, and hand the text to an external voice program such as Piper. The code here is written fresh (the patch is GPL-2.0, like Exult, and was read only to learn from it). It differs in using the platform's own voices through a backend interface, and in handing the rendered audio to Exult's mixer.

## Turning it on

Options, Audio page: **Read aloud** (Off or On) and **Narrator voice**. The voice list is filled from the system once Read aloud is On and applied; reopen Options to see it. The list shows each voice's language and quality, best first. Changes apply from the next conversation.

| Key (`exult.cfg`, `config/audio/tts/`) | Values | Default | Meaning |
|---|---|---|---|
| `enabled` | `off`, `on` (`yes` and `no` are read too) | `off` | Read conversations aloud. |
| `backend` | `auto`, `system`, `speechd`, `command`, `fake` | `auto` | `auto`: the command if one is set, then the platform voice (macOS, Windows), then speech-dispatcher (Linux). `fake` is a test tone. |
| `voice` | voice identifier, or empty / `auto` | empty | The narrator voice. Empty: the best voice installed (see below). |
| `command` | a command line | empty | A voice program: text on its standard input, WAV or raw PCM on its standard output. |
| `command_rate` | 8000 to 96000 | `22050` | Sample rate of raw PCM from the command (a WAV states its own). |
| `rate` | 50 to 200 | `100` | Speed in per cent of the voice's own. |
| `volume` | 0 to 100 | `100` | Per cent, on top of the speech volume. |
| `avatar_voice` | a voice id, or empty | empty (auto) | The voice for the answer the player picks. Auto: the best other voice of the Avatar's gender (the narrator's voice is avoided); with one voice installed, the same voice at a lower or higher pitch. |
| `speaker_names` | `yes`, `no` | `no` | Name the speaker on the first line after the speaker changes. Off by default: only what the NPC says is read. |
| `pacing` | `smooth`, `off` | `smooth` | Render a line a sentence at a time and set its pauses (see Pacing). `off`: as the voice makes it. |
| `pause_sentence` | 0 to 2000 | `280` | Milliseconds between two sentences (pacing `smooth`). |
| `pause_clause` | 0 to 1000 | `110` | Milliseconds a pause at a comma, colon or semicolon is cut to (pacing `smooth`). |

## Choosing the voice

With no voice set, Exult takes the best voice installed for the game's language (`en`, `fr`, `de` or `es`, from the game's language setting). Quality comes first: Premium, then Enhanced, then Standard. Among voices of equal quality, English prefers en-GB, then en-AU, then en-US; other languages prefer their own country (fr-FR, de-DE, es-ES). Novelty voices (Bells, Zarvox and similar) are never picked by themselves. A voice installed later is used from the next conversation with no setting changed.

Standard (compact) voices sound robotic. On macOS, when only Standard voices are installed, the Options help line says how to add a better one: System Settings > Accessibility > Spoken Content > System voice > Manage Voices, then download a Premium voice, for example English (UK) or (Australia). Siri voices cannot be used by apps.

## A neural voice: Piper and other programs

For a natural voice that does not depend on the system, set `config/audio/tts/command` to a voice program. Exult writes the text of each line to a temporary file and runs the command with that file as its standard input. Whatever the command writes to standard output is read as a WAV file (16-bit PCM) or, if it is not a WAV, as raw 16-bit mono little-endian PCM at `command_rate`. The audio is then played through Exult's mixer, so it follows Exult's speech volume and pause. The text never becomes part of the command line. Nothing is bundled with Exult; install the program and a voice yourself.

[Piper](https://github.com/rhasspy/piper) (an offline neural voice) with a downloaded voice model:

```xml
<tts>
  <enabled>on</enabled>
  <command>piper --model /path/to/en_GB-alan-medium.onnx --output-raw</command>
  <command_rate>22050</command_rate>
</tts>
```

`--output-raw` writes raw PCM at the model's sample rate (see the model's `.onnx.json`, `audio.sample_rate`); set `command_rate` to match. A program that writes a WAV to standard output needs no `command_rate`, since the rate is read from the file. espeak-ng, for example: `espeak-ng --stdout -v en-gb` (WAV). On Windows the command runs through `cmd`, so use a full path in double quotes if it has spaces.

A new line or a stop drops the result of a command that is still running; the program itself is not stopped (one line is short). The first line can be slow while the program loads its model.

## What is spoken

- Each page of an NPC's text, once, when it is shown, in the narrator voice. No speaker name is read (`speaker_names` can turn it back on).
- The answer the player picks, once, in the Avatar's own voice, before the NPC replies. The NPC's next page is rendered at once and starts after the answer has been said.
- Never: the speaker's name (by default), the list of answers while it is on screen, menus, help lines, the history.

The text is cleaned first (`Speech_text::clean`):

- The click marker `*` and carriage returns are dropped. `^x` is a capital. `@` is a quote. Runs of white space collapse.
- A line break or `~` page break after unfinished text, and an ellipsis (`...` or `…`), become a sentence pause (a full stop), so the voice breathes where the writer did. Old forms (thee, thou, 'tis) are left as written and the pronunciation list (below) says how they sound.
- Control characters are dropped. Bytes of the game fonts are mapped to UTF-8 with the font map.
- Serpentine runes, and anything set in a rune font, are dropped, so unread script is never spoken.
- The placeholder `<Avatar>` is replaced with the Avatar's name.
- A page with nothing speakable is silent and stops the line before it.

## Spoken forms of names and old words
Voices get names and old English wrong ("dost" for "dust", "Iolo" for "eye-OH-low"). Before a line is spoken, each word is looked up in a pronunciation list:
- **The Edition's list**, `data/tts_pronounce.txt` (bundled in `exult.flx`, 440 or so entries): the Serpent Isle and Ultima names (the companions, the NPCs, places, peoples and things), the spell words (Por, Kal, Vas ...), archaic forms (thee, thou, thy, dost, doth, hast, canst, mayest, knowest, 'tis, o'er, ne'er ...), dialect spellings (somethin, goin, cap'n) and sounds (hmmm, hrmph).
- **A mod's or player's list**, `<PATCH>/tts_pronounce.txt`, read after the bundled one. A line for a word replaces the bundled line, so a mod can correct or add words.
One entry per line, `#` starts a comment:
```
# word = respelling
dost = dust
# word = ipa:phonemes | respelling
iolo = ipa:aɪˈoʊloʊ | eyeoloh
# an abbreviation takes its full stop
dr. = Doctor
```
The macOS voice takes IPA through SSML (`<phoneme alphabet="ipa">`, measured: the voice honours it and the audio changes with the phonemes). Other voices (Windows, speech-dispatcher, a command) say the respelling, so every entry has one. Matching is on whole words, any case. A word is letters, digits and inner apostrophes (`thou'rt`); a leading apostrophe belongs to the word when the entry has one (`'tis`); a possessive `'s` after a word with an entry is kept (`Iolo's`). The speaker's name goes through the list too. Both files are read when a conversation starts.
To hear the list: `tools/tts/speak-test.sh` (macOS) speaks the words in `tools/tts/test-words.txt`, or the words you give it, or `--guess` (entries marked `(guess)` in the list: worked out from the spelling, not heard), `--all`, `--compare` (the voice's own reading first). `--no-play DIR` only renders WAV files.
## Pacing
A voice pauses as long at a comma as at a full stop. Measured with the macOS Premium en-GB voice (Jamie): 390 ms at a comma, colon or semicolon, 260 ms at a stop. A long NPC line has many commas, so it comes out in short pieces, which sounds like a stutter. With `pacing` = `smooth` (the default) the line is paced like this:
- A backend that restarts cheaply (macOS, the test voice) renders the line **a sentence at a time**. The sentence ends are found in the text; a title ("Mr.") or a number ("3.5") does not end one.
- The silence at the start and end of each sentence is dropped; a silence inside a sentence (at a comma) of 160 ms or more is cut to `pause_clause` (110 ms); the sentences are joined with `pause_sentence` (280 ms) of silence. The result is one buffer, so the mixer plays it with no gap of its own.
- Rendering costs about 55 ms a sentence once the voice is loaded. The first line of a voice takes about 450 ms more, so the voice is loaded (`warm_up`, nothing audible) when read-aloud is switched on.
- `pacing` = `off` leaves the line as the voice makes it (the earlier behaviour). Backends that play on their own (speech-dispatcher) or that start a program for each piece (a command) are not split.
- The Avatar's answer and the NPC's reply: the reply is rendered while the answer is playing and starts as soon as the answer ends, after a short pause, instead of waiting for the answer to finish before it is rendered.
## Stopping

Speech stops at once when the page is advanced (click, key), an answer is chosen, Escape is pressed, or the conversation window closes. A new page replaces the line being spoken. It never blocks the game loop. A backend works on its own thread (or the platform's), and hands the rendered audio over. The game loop plays it on the main thread while the conversation waits for input. Every line has a generation number, so audio for a line that was stopped is dropped.

## Audio path

| Platform | Voice | Audio |
|---|---|---|
| macOS | `AVSpeechSynthesizer` (`audio/speech_mac.mm`, the same source serves iOS) | Rendered with `writeUtterance:toBufferCallback:` into PCM, wrapped as WAV and played through Exult's mixer at the speech volume, so it follows Exult's volume and pause. |
| Windows | SAPI 5 `ISpVoice` (`audio/speech_win.cc`) | Rendered into a memory stream (22 kHz, 16 bit, mono), then the mixer, as on macOS. Written from the SAPI documentation; not run on the machine that wrote it (see below). SAPI does not offer the newer "natural" Narrator voices of Windows 11. |
| Linux and other POSIX | speech-dispatcher (`audio/speech_speechd.cc`), `libspeechd` opened with `dlopen` at run time | The server plays the audio itself, so the mixer does not carry it: stop is `spd_cancel`, volume is sent with `spd_set_volume`. A machine without speech-dispatcher reports the backend unavailable. |
| Any | A voice program (`audio/speech_cmd.cc`) | Its WAV or raw PCM through the mixer. |

If Exult's audio is off, the platform voice plays the line on its own output and the system volume applies.

The macOS voice needs the main run loop to turn to deliver its audio. The conversation wait loop calls `Tts::pump()` for that, and to start the rendered line in the mixer.

## For testers

Diagnostics, for tests and bug reports only: `EXULT_TTS_LOG=1` prints one line per event (`configure`, `voice auto`, `pronounce`, `say`, `sentence`, `start`, `stop`, `drop`), each ending in `t=<ms>` so the gaps can be measured. `EXULT_TTS_TRACE=1` (macOS) prints one line per buffer the system voice delivers. `EXULT_TTS_DUMP=<folder>` keeps each rendered line as a WAV file there. The Windows backend and the speech-dispatcher backend are only compiled in CI. They need a person on that system: turn read-aloud on, talk to an NPC, and check three things: the voice speaks, it stops when the page is advanced, and it follows the speech volume (Windows) or the system volume (Linux).

## Files

`audio/Speech.{h,cc}` (text clean-up, spoken forms, voice choice, queue, WAV reading and writing, backend interface; no engine includes), `audio/Tts.{h,cc}` (the one call the engine makes, config, mixer), `audio/speech_mac.mm`, `audio/speech_win.cc`, `audio/speech_speechd.cc`, `audio/speech_cmd.cc`, `audio/speech_fake.cc`, `audio/Speech_test.cc` (unit tests, `make check`), hooks in `gumps/Mui_dialogue.cc`, the rows in `gumps/Mui_options_model.cc`.

## Design choices
- **Off means absent.** Every hook tests `Tts::get().enabled()` first. With read-aloud off, `configure()` reads one key and returns: no backend, no library, no thread. The driver log of a conversation with it off equals the base build's log (card, stock-unchanged proof).
- **One backend interface, the platform voice first.** `Speech_backend` (`audio/Speech.h`, no SDL and no engine includes) has a macOS, a Windows, a speech-dispatcher, a command and a fake implementation. zirize's patch (discussion #1074) works on POSIX only, through an external program, which was the objection raised there. The platform voices make it cross-platform, and the command backend keeps his approach for people who want Piper.
- **Render to a buffer and play it through Exult's mixer** where the platform allows it, so speech follows Exult's speech volume and pause. Only speech-dispatcher plays on its own.
- **Never block the game loop.** A backend renders on its own thread. The conversation wait loop calls `Tts::pump()` to hand finished audio to the mixer. Every line carries a generation number, so audio for a stopped line is dropped.
- **Pace the line ourselves.** The macOS voice pauses 384 to 391 ms at a comma and 257 to 262 ms at a full stop (measured 4 Dec), so a long line stuttered. The renderer works a sentence at a time, trims the edges, cuts inner silences of 160 ms or more to 110 ms and joins sentences with 280 ms. It works on the audio, so it needs no SSML and no particular voice. `pacing=off` is the rollback.
- **A pronunciation list in data, not code.** `data/tts_pronounce.txt` is bundled in `exult.flx`, and `<PATCH>/tts_pronounce.txt` overrides it per line. Each entry has a respelling that every voice can say, and an optional IPA form for voices that take SSML (macOS).
- **Only story text.** Menus, help lines and the answer list are not read, and by default neither is the speaker's name.

## Timings and cost
Measured by `.agents/tasks/tts-polish/report.md` (4 Dec, headless, dummy video and audio drivers, the real macOS backend, voice Jamie, Premium en-GB):
- A cold voice costs about 450 ms the first time (probe: 456 ms, then 52 and 60 ms). After that, about 55 ms per sentence.
- First page of a conversation, a 20 s line of three sentences: 1113 ms from `say` to `start`. Later pages: 48 ms (`say` at t=3134, `start` at t=3182). The voice is warmed up when read-aloud is switched on, and the report still records the first line paying about 0.6 s.
- Pauses longer than 100 ms in the first test line, in ms. Before pacing: 208, 255, 363, 272, 339, 260, 414, 369 (longest 414). After: 110, 280, 110, 110, 110, 280, 110, 110 (longest 280).
- The NPC's reply after the Avatar's answer was rendered 56 ms after the answer was handed over, and started as the answer ended (280 ms pause).

Budgets:
- **Frame time and UI budget: not measured.** A conversation wait is not one of the four bench scenes, and the bench slot was taken during the original step (card, Performance). No budget run for read-aloud alone is recorded in the batch 12 or batch 14 results.
- **Idle cost:** none when off. When on, work runs on events (a page shown, a key), and `pump()` returns at once when nothing is rendering. No per-frame polling outside a conversation wait.
- **Sanitisers (batch 14, `.agents/tasks/integration/batch14/batch-results.md`):** ASan+UBSan 0 reports on the scenarios. TSan on the fake, auto and command backends, 3 runs each, music off: 0 reports, 21/0 each. With music on, TSan reports two races in upstream's MIDI driver (`shared_ptr<MidiDriver>`), which also appear with TTS off and contain no TTS frame. `leaks --atExit`: the TTS conversation run was identical on batch 14 and batch 13 (453 leaks, 1965152 bytes), so nothing new. Batch 14 found and fixed two TSan findings (a log written from a worker thread, and the macOS warm-up block reading a dead stack string, `acf15c54f`).
- **Unit tests:** `make -C audio check`, `speech_test`. It had 86 checks at the 29 Nov build, and the pacing and renderer checks were added on 4 Dec.
- CI for the batch head: green except ci-macos, which GitHub never gave a runner (capacity). The Windows and speech-dispatcher backends are compiled in CI and have not been run by a person.

## Known limits

- The Classic conversation style (the original face-and-text view) is not read yet; the hook is the same `Tts::say` call in `Conversation::show_npc_message`.
- Books, scrolls and signs wait for readable-books (page callback) and `Sign_gump`.
- No separate keys yet to stop or repeat a line (`TTS_STOP`, `TTS_REPEAT` are reserved in the registry).
- The music is not lowered while a line is spoken.
- The "auto advance" option of the conversation panel counts reading time from the text length, not from the speech.
- One narrator voice; per-character voices and `tts_names.txt` come later.
- Inside one page of the themed view, a line break of the usecode text is already a space (the panel flattens it before paging), so only breaks between pages and ellipses become pauses there.
- The Windows (SAPI) and speech-dispatcher backends were written from the API documents and have not been heard. The same goes for the command backend with a real neural voice.
- With SAPI, speech-dispatcher or a command, a line is rendered whole, so those voices keep their own comma pauses. The pronunciation list reaches them only as respellings.
- 105 of the roughly 440 pronunciation entries are marked `(guess)`: worked out from spelling and lore, not heard. The IPA stress mark can make the macOS voice slow (Iolo took 2193 ms against 1586 ms plain in a carrier sentence).
- The first line of a session pays the voice's cold start (about 0.6 s after the warm-up).
- A build or machine with no voice reports "Read-aloud unavailable" in the Options row and does nothing else.

## What's next
Re-phased on 6 Dec (James approved): TTS 1.1 and TTS for books take the free H2 slot in Phase 2a.
- **Books and scrolls**, through `Mui_book_window::set_page_shown_callback` and `plain_text()` (readable-books, integrated in batch 12). The hook exists and nothing speaks yet.
- **TTS 1.1:** a voice per character, read from the registry's generated `mod/npcs/tts_cast.txt` (153 rows). No engine code reads it yet, and reading it is TTS 1.1's one new piece. The paused `feature/tts-voices` branch (67c8c70fb) holds earlier work.
- The Classic conversation path (`Conversation::show_npc_message`), signs (`Sign_gump`), the `TTS_STOP` and `TTS_REPEAT` keys and a music duck.
- A person to run the Windows and Linux backends.
- Listening checks of the guessed pronunciations: `tools/tts/speak-test.sh --guess`.
