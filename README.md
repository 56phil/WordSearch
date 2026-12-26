# WordSearch

Generate 5x5 grids of unique characters from a list of five letter words.

The program reads a word list, validates every word (five alphabetic letters, no
repeated letter), scores each word by how often its letters occur in the file,
and then recursively searches for sets of five words that share no letters. A
solution's score is the sum of its words' scores. Solutions are printed as they
are found and written to a results file.

## Requirements

| Tool | Version | Notes |
| --- | --- | --- |
| C++ compiler | C++17 | AppleClang, `clang++` or `g++` |
| CMake | 3.20+ | `brew install cmake` |
| Ninja | any | used by the presets; `brew install ninja` |
| ncurses | system | `find_package(Curses)` |
| ApplicationServices | system | macOS only, linked with the framework |
| [Catch2](https://github.com/catchorg/Catch2) | 3.x | optional: fetched automatically when not installed |
| `clang-format`, `clang-tidy` | any | optional: enable the format/tidy targets |

The interactive front end includes `<ncurses.h>` and, on macOS,
`<ApplicationServices/ApplicationServices.h>`; CMake links both for the
executable only.

## Build and run

```sh
cmake --preset release
cmake --build --preset release
./build/release/wordsearch words.txt
./build/release/wordsearch words.txt results.txt kept-words.txt
```

| Argument | Meaning |
| --- | --- |
| `<words-file>` | whitespace separated word list; required |
| `[results-file]` | destination for the solutions; default is a timestamped `*results.txt` in the working directory |
| `[dupeless-file]` | when given, the validated words are written to a timestamped copy of this path |

`--help` (`-h`) prints usage. Exit codes: `0` success, `1` the word file did not
open, `2` a usage error, `42` the file contained no valid words.

Presets are defined in `CMakePresets.json`:

| Preset | Purpose |
| --- | --- |
| `debug` | `-g`, no optimisation |
| `release` | `-O3` (CMake default release flags) |
| `asan` | debug with AddressSanitizer and UBSan |
| `ci` | release with warnings as errors |

Without Ninja, configure a single directory by hand:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/wordsearch words.txt
```

## Tests

[`Catch2`](https://github.com/catchorg/Catch2) v3 drives the unit tests. CMake
uses an installed copy when available and otherwise fetches v3.8.1.

```sh
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

The suite covers word validation and scoring, loading (lowercasing, dedupe,
rejection, ordering), `Solution` behaviour and formatting, the exhaustive search
on tiny word lists, and the output writer. Small CLI tests exercise `--help`,
bad arguments, an unreadable file, and a bounded run over a five word file.

The sanitizer preset runs the same suite under ASan/UBSan:

```sh
cmake --preset asan
cmake --build --preset asan
ctest --preset asan
```

## Tooling

| Command | Effect |
| --- | --- |
| `cmake --build --preset debug --target format` | rewrite sources with `.clang-format` |
| `cmake --build --preset debug --target format-check` | fail on unformatted sources |
| `cmake --build --preset debug --target tidy` | run `.clang-tidy` over `src/` |

The format and tidy targets are only created when `clang-format` and
`clang-tidy` are found. Homebrew's LLVM is keg-only, so its tools live in
`/opt/homebrew/opt/llvm/bin`; CMake looks there as well.

`.editorconfig`, `.clang-format` and `.clang-tidy` keep editors and CI
consistent.

## Editor support

CMake writes `compile_commands.json` into each preset build directory
(`build/release/compile_commands.json`, ...). Point clangd at it, for example
with a symlink at the repository root:

```sh
ln -sf build/release/compile_commands.json compile_commands.json
```

The symlink is git-ignored.

## Continuous integration

`.github/workflows/ci.yml` runs on every push and pull request on
`macos-latest` (ApplicationServices): configure the `ci` preset, build, run
`ctest`, check formatting with a pinned clang-format, and run clang-tidy.

## Project layout

```text
CMakeLists.txt          targets, dependencies, tooling targets
CMakePresets.json       debug / release / asan / ci presets
src/
  wordsearch.hpp        Word, Solution and search primitives
  wordsearch.cpp
  main.cpp              CLI, timing and output
tests/
  test_wordsearch.cpp
.github/workflows/ci.yml
```

## How it works

| Function | Role |
| --- | --- |
| `ws::Word(text)` | Validates a five letter word: alphabetic, every letter once. |
| `ws::Word::setScore(freq)` | Sums the frequencies of the word's letters. |
| `ws::augmentFreqMap(freq, text)` | Adds one count per character of `text`. |
| `ws::readWords(in, err, words, freq)` | Reads, lowercases, dedupes, validates, scores and sorts the file contents; reports rejected words. |
| `ws::Solution` | Holds up to five words whose letters are disjoint; formats score, sorted words and duration. |
| `ws::searchSolutions(words, ...)` | Depth-first search over the sorted words; keeps each distinct set once, keyed by its sorted letters. |
| `ws::writeWords(out, words)` | Writes one validated word per line. |

`main` parses the command line, reports load statistics, prints every new
solution with its elapsed time, and writes the results file.

## Notes

- `solutionId` concatenates the sorted words, so the same grid found through a
  different insertion order is reported once.
- The search is exponential in the number of valid words. The CLI smoke test
  uses exactly five disjoint words to stay bounded.
