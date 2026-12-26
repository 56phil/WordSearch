#include "wordsearch.hpp"

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_set>
#include <vector>

namespace {

ws::WordList makeWords(const std::vector<std::string>& texts,
                       const ws::FrequencyMap& frequencies) {
  ws::WordList words;
  for (const auto& text : texts) {
    ws::Word word(text);
    word.setScore(frequencies);
    words.push_back(word);
  }
  ws::sortWords(words);
  return words;
}

ws::FrequencyMap uniformFrequencies(const std::vector<std::string>& texts) {
  ws::FrequencyMap frequencies;
  for (const auto& text : texts) {
    ws::augmentFreqMap(frequencies, text);
  }
  return frequencies;
}

} // namespace

TEST_CASE("Word accepts five unique letters", "[word]") {
  const ws::Word word("abcde");
  CHECK(word.text() == "abcde");
  CHECK(word.score() == 0);
  CHECK(ws::Word("ABCDE").text() == "ABCDE");
}

TEST_CASE("Word rejects malformed words", "[word]") {
  CHECK_THROWS_AS(ws::Word(""), ws::DataValidationException);
  CHECK_THROWS_AS(ws::Word("abcd"), ws::DataValidationException);
  CHECK_THROWS_AS(ws::Word("abcdef"), ws::DataValidationException);
  CHECK_THROWS_AS(ws::Word("abcee"), ws::DataValidationException);
  CHECK_THROWS_AS(ws::Word("abc1e"), ws::DataValidationException);
  CHECK_THROWS_AS(ws::Word("ab de"), ws::DataValidationException);
}

TEST_CASE("augmentFreqMap counts every character", "[scoring]") {
  ws::FrequencyMap frequencies;
  ws::augmentFreqMap(frequencies, "aab");
  ws::augmentFreqMap(frequencies, "a");

  CHECK(frequencies['a'] == 3);
  CHECK(frequencies['b'] == 1);
  CHECK(frequencies['c'] == 0);
  CHECK(ws::scoreString(frequencies, "ab") == 4);
  CHECK(ws::scoreString(frequencies, "c") == 0);
}

TEST_CASE("Word scores the sum of letter frequencies", "[scoring]") {
  const ws::FrequencyMap frequencies = uniformFrequencies({"abcde", "fghij"});
  ws::Word word("abcde");
  word.setScore(frequencies);
  CHECK(word.score() == 5);

  ws::Word absent("vwxyz");
  absent.setScore(frequencies);
  CHECK(absent.score() == 0);
}

TEST_CASE("readWords validates, lowercases, dedupes and scores", "[loading]") {
  std::istringstream input("abcde\nfghij\nABCDE\nabcde\nbad\nxy\n");
  std::ostringstream errors;
  ws::WordList words;
  ws::FrequencyMap frequencies;

  const ws::LoadStats stats = ws::readWords(input, errors, words, frequencies);

  CHECK(stats.linesRead == 6);
  CHECK(stats.rejected == 2);
  REQUIRE(words.size() == 2);
  CHECK(words[0].text() == "fghij");
  CHECK(words[1].text() == "abcde");
  CHECK(words[0].score() == 5);
  CHECK(words[1].score() == 18);
  CHECK(errors.str().find("bad") != std::string::npos);
  CHECK(errors.str().find("xy") != std::string::npos);
}

TEST_CASE("sortWords orders by score then text", "[loading]") {
  ws::FrequencyMap frequencies;
  ws::augmentFreqMap(frequencies, "vwxyz");
  ws::WordList words =
      makeWords({"abcde", "fghij", "klmno", "vwxyz"}, frequencies);
  CHECK(words.front().text() == "abcde");
  CHECK(words.back().text() == "vwxyz");
}

TEST_CASE("readWords reads a file", "[loading]") {
  const auto path =
      std::filesystem::temp_directory_path() /
      ("wordsearch-test-" +
       std::to_string(
           std::chrono::steady_clock::now().time_since_epoch().count()) +
       ".txt");
  {
    std::ofstream output(path);
    output << "abcde\nfghij\n12345\n";
  }

  std::ifstream input(path);
  REQUIRE(input.is_open());
  std::ostringstream errors;
  ws::WordList words;
  ws::FrequencyMap frequencies;
  const ws::LoadStats stats = ws::readWords(input, errors, words, frequencies);
  input.close();
  std::filesystem::remove(path);

  CHECK(stats.linesRead == 3);
  CHECK(stats.rejected == 1);
  REQUIRE(words.size() == 2);
  CHECK(words[0].text() == "abcde");
}

TEST_CASE("Solution rejects overlapping letters", "[solution]") {
  const ws::FrequencyMap frequencies = uniformFrequencies({"abcde"});
  const ws::Word first("abcde");
  const ws::Word overlap("abfgh");

  ws::Solution solution;
  CHECK(solution.isEmpty());
  CHECK(solution.canAddWord(first));
  solution.addWord(first);
  CHECK(solution.size() == 1);
  CHECK_FALSE(solution.canAddWord(overlap));

  solution.removeWord(first);
  CHECK(solution.isEmpty());
  CHECK(solution.canAddWord(overlap));
}

TEST_CASE("Solution holds at most five words", "[solution]") {
  const std::vector<std::string> texts = {"abcde", "fghij", "klmno", "pqrst",
                                          "uvwxy"};
  const ws::WordList words = makeWords(texts, uniformFrequencies(texts));

  ws::Solution solution;
  for (const auto& word : words) {
    REQUIRE(solution.canAddWord(word));
    solution.addWord(word);
  }
  CHECK(solution.isSolved());
  CHECK(solution.size() == 5);
  CHECK_THROWS_AS(solution.addWord(words.front()), ws::SolutionException);
  CHECK_FALSE(solution.canAddWord(ws::Word("abcde")));
}

TEST_CASE("Solution formats score, sorted words and duration", "[solution]") {
  const std::vector<std::string> texts = {"abcde", "fghij", "klmno", "pqrst",
                                          "uvwxy"};
  const ws::FrequencyMap frequencies = uniformFrequencies(texts);
  const ws::WordList words = makeWords(texts, frequencies);

  ws::Solution solution;
  for (const auto& word : words) {
    solution.addWord(word);
  }
  solution.setScore();

  CHECK(solution.getScore() == 25);
  CHECK(solution.format(0) == "25 abcde fghij klmno pqrst uvwxy 0");
  CHECK(solution.format(42) == "25 abcde fghij klmno pqrst uvwxy 42");
}

TEST_CASE("searchSolutions finds the single five letter partition",
          "[search]") {
  const std::vector<std::string> texts = {"abcde", "fghij", "klmno", "pqrst",
                                          "uvwxy"};
  const ws::WordList words = makeWords(texts, uniformFrequencies(texts));

  ws::Solution current;
  ws::SolutionList solutions;
  std::unordered_set<std::string> ids;
  ws::searchSolutions(words, current, solutions, ids);

  REQUIRE(solutions.size() == 1);
  CHECK(ids.size() == 1);
  CHECK(ids.count("abcdefghijklmnopqrstuvwxy") == 1);
  CHECK(solutions.front().size() == 5);
}

TEST_CASE("searchSolutions reports every new solution", "[search]") {
  const std::vector<std::string> texts = {"abcde", "fghij", "klmno", "pqrst",
                                          "uvwxy"};
  const ws::WordList words = makeWords(texts, uniformFrequencies(texts));

  ws::Solution current;
  ws::SolutionList solutions;
  std::unordered_set<std::string> ids;
  std::vector<std::string> reported;
  ws::searchSolutions(
      words, current, solutions, ids,
      [&reported](const ws::Solution& solution, std::size_t index) {
        CHECK(index == reported.size() + 1);
        reported.push_back(ws::solutionId(solution));
      });

  CHECK(reported == std::vector<std::string>{"abcdefghijklmnopqrstuvwxy"});
}

TEST_CASE("searchSolutions finds no grid when words share letters",
          "[search]") {
  const std::vector<std::string> texts = {"abcde", "abfgh", "klmno", "pqrst",
                                          "uvwxy"};
  const ws::WordList words = makeWords(texts, uniformFrequencies(texts));

  ws::Solution current;
  ws::SolutionList solutions;
  std::unordered_set<std::string> ids;
  ws::searchSolutions(words, current, solutions, ids);

  CHECK(solutions.empty());
}

TEST_CASE("writeWords emits one word per line", "[io]") {
  const std::vector<std::string> texts = {"abcde", "fghij"};
  const ws::WordList words = makeWords(texts, uniformFrequencies(texts));

  std::ostringstream output;
  ws::writeWords(output, words);
  CHECK(output.str() == "abcde\nfghij\n");
}
