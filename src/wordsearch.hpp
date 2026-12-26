#pragma once

#include <cstddef>
#include <exception>
#include <functional>
#include <iosfwd>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace ws {

// Number of letters in a word and words in a solution.
inline constexpr int kSolutionSize = 5;

// Number of times each character occurs in the input word list.
using FrequencyMap = std::unordered_map<int, unsigned long>;

class DataValidationException : public std::exception {
public:
  explicit DataValidationException(std::string errorMessage)
      : errorMessage(std::move(errorMessage)) {}

  [[nodiscard]] const char* what() const noexcept override {
    return errorMessage.c_str();
  }

private:
  std::string errorMessage;
};

class SolutionException : public std::exception {
public:
  explicit SolutionException(std::string errorMessage)
      : errorMessage(std::move(errorMessage)) {}

  [[nodiscard]] const char* what() const noexcept override {
    return errorMessage.c_str();
  }

private:
  std::string errorMessage;
};

/*******************************************************************************
 A validated five letter word with a frequency based score.
 *******************************************************************************/
class Word {
public:
  Word() = default;

  // Validates the word: exactly kSolutionSize alphabetic characters, each
  // letter appearing once.
  explicit Word(std::string text);

  void setScore(const FrequencyMap& frequencies);

  [[nodiscard]] const std::string& text() const {
    return text_;
  }
  [[nodiscard]] int score() const {
    return score_;
  }

  bool operator==(const Word& other) const {
    return text_ == other.text_ && score_ == other.score_;
  }
  bool operator<(const Word& other) const {
    return score_ != other.score_ ? score_ < other.score_ : text_ < other.text_;
  }

private:
  std::string text_;
  int score_ = 0;
};

// Lowercases every character of `text` in place.
void makeLowercase(std::string& text);

// Adds one occurrence of every character of `text` to `frequencies`.
void augmentFreqMap(FrequencyMap& frequencies, const std::string& text);

// Sum of the frequencies of the characters of `text`.
unsigned long scoreString(const FrequencyMap& frequencies,
                          const std::string& text);

/*******************************************************************************
 A partial or complete set of words whose letters are all distinct.
 *******************************************************************************/
class Solution {
public:
  [[nodiscard]] bool canAddWord(const Word& word) const;
  [[nodiscard]] bool isEmpty() const {
    return words.empty();
  }
  [[nodiscard]] bool isSolved() const {
    return words.size() == static_cast<std::size_t>(kSolutionSize);
  }
  [[nodiscard]] std::size_t size() const {
    return words.size();
  }
  [[nodiscard]] const std::vector<Word>& getWordCollection() const {
    return words;
  }

  void addWord(const Word& word);
  void removeWord(const Word& word);
  void reset();

  void setScore();
  [[nodiscard]] int getScore() const {
    return score;
  }

  // "score word1 word2 ... duration": words sorted, no trailing newline.
  [[nodiscard]] std::string format(unsigned long durationMillis) const;

private:
  std::vector<Word> words;
  std::unordered_set<int> letters;
  int score = 0;
};

using WordList = std::vector<Word>;
using SolutionList = std::vector<Solution>;

// Orders words by ascending score, breaking ties by text so the order is
// deterministic.
void sortWords(WordList& words);

struct LoadStats {
  std::size_t linesRead = 0;
  std::size_t rejected = 0;
};

// Reads whitespace separated words from `input`, resets `frequencies`, keeps
// the validated unique words in `words` (sorted) and reports validation
// failures on `errorLog`.
LoadStats readWords(std::istream& input, std::ostream& errorLog,
                    WordList& words, FrequencyMap& frequencies);

// Canonical identifier of a solution: its sorted words concatenated.
std::string solutionId(const Solution& solution);

using SolutionCallback = std::function<void(const Solution&, std::size_t)>;

// Recursive search for five word sets with no repeated letters. Every newly
// discovered solution is appended to `solutions` and reported through
// `onSolution` when it is not null.
void searchSolutions(const WordList& words, Solution& current,
                     SolutionList& solutions,
                     std::unordered_set<std::string>& solutionIds,
                     SolutionCallback onSolution = nullptr);

void writeWords(std::ostream& output, const WordList& words);

} // namespace ws
