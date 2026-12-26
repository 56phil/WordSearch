#include "wordsearch.hpp"

#include <algorithm>
#include <cctype>
#include <istream>
#include <ostream>
#include <stdexcept>
#include <utility>

namespace ws {

Word::Word(std::string text) {
  if (text.size() != static_cast<std::size_t>(kSolutionSize)) {
    throw DataValidationException("Must have exactly five letters.");
  }

  std::unordered_set<int> seen;
  for (char c : text) {
    if (!std::isalpha(static_cast<unsigned char>(c))) {
      throw DataValidationException("All characters must be letters.");
    }
    if (seen.count(c) > 0) {
      throw DataValidationException("All letters in word must be unique.");
    }
    seen.insert(c);
  }
  text_ = std::move(text);
}

void Word::setScore(const FrequencyMap& frequencies) {
  score_ = 0;
  for (char c : text_) {
    const auto found = frequencies.find(c);
    if (found != frequencies.end()) {
      score_ += static_cast<int>(found->second);
    }
  }
}

void makeLowercase(std::string& text) {
  std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
}

void augmentFreqMap(FrequencyMap& frequencies, const std::string& text) {
  for (char c : text) {
    frequencies[c]++;
  }
}

unsigned long scoreString(const FrequencyMap& frequencies,
                          const std::string& text) {
  unsigned long sum = 0;
  for (char c : text) {
    const auto found = frequencies.find(c);
    if (found != frequencies.end()) {
      sum += found->second;
    }
  }
  return sum;
}

bool Solution::canAddWord(const Word& word) const {
  for (char c : word.text()) {
    if (letters.count(c) > 0) {
      return false;
    }
  }
  return words.size() < static_cast<std::size_t>(kSolutionSize);
}

void Solution::addWord(const Word& word) {
  if (words.size() >= static_cast<std::size_t>(kSolutionSize)) {
    throw SolutionException(" Solution size error.");
  }
  for (char c : word.text()) {
    letters.insert(c);
  }
  words.push_back(word);
}

void Solution::removeWord(const Word& word) {
  for (char c : word.text()) {
    letters.erase(c);
  }
  const auto found =
      std::find_if(words.begin(), words.end(), [&word](const Word& candidate) {
        return candidate == word;
      });
  if (found != words.end()) {
    words.erase(found);
  }
}

void Solution::reset() {
  letters.clear();
  words.clear();
  score = 0;
}

void Solution::setScore() {
  score = 0;
  for (const auto& word : words) {
    score += word.score();
  }
}

std::string Solution::format(unsigned long durationMillis) const {
  std::vector<std::string> text;
  text.reserve(words.size());
  for (const auto& word : words) {
    text.push_back(word.text());
  }
  std::sort(text.begin(), text.end());

  std::string result = std::to_string(score);
  for (const auto& word : text) {
    result += ' ';
    result += word;
  }
  result += ' ';
  result += std::to_string(durationMillis);
  return result;
}

void sortWords(WordList& words) {
  std::stable_sort(words.begin(), words.end(),
                   [](const Word& a, const Word& b) { return a < b; });
}

LoadStats readWords(std::istream& input, std::ostream& errorLog,
                    WordList& words, FrequencyMap& frequencies) {
  static const std::string alphabet("abcdefghijklmnopqrstuvwxyz");
  frequencies.clear();
  for (char c : alphabet) {
    frequencies[c] = 0;
  }

  LoadStats stats;
  std::unordered_set<std::string> lines;
  std::string element;
  while (input >> element) {
    stats.linesRead++;
    makeLowercase(element);
    lines.insert(element);
    augmentFreqMap(frequencies, element);
  }

  for (const auto& line : lines) {
    try {
      Word word(line);
      word.setScore(frequencies);
      words.push_back(word);
    } catch (const DataValidationException& e) {
      stats.rejected++;
      errorLog << "Data validation error: \t" << line << " \t" << e.what()
               << '\n';
    }
  }

  sortWords(words);
  return stats;
}

std::string solutionId(const Solution& solution) {
  std::vector<std::string> text;
  text.reserve(solution.getWordCollection().size());
  for (const auto& word : solution.getWordCollection()) {
    text.push_back(word.text());
  }
  std::sort(text.begin(), text.end());

  std::string id;
  for (const auto& word : text) {
    id += word;
  }
  return id;
}

namespace {

void pushCurrentSolutionOnSolutions(Solution& current, SolutionList& solutions,
                                    std::unordered_set<std::string>& ids,
                                    SolutionCallback& onSolution) {
  std::string id = solutionId(current);
  if (ids.count(id) > 0) {
    return;
  }
  ids.insert(id);
  current.setScore();
  solutions.push_back(current);
  if (onSolution) {
    onSolution(solutions.back(), solutions.size());
  }
}

void recursiveSearch(const WordList& words, Solution& current,
                     SolutionList& solutions,
                     std::unordered_set<std::string>& ids,
                     SolutionCallback& onSolution) {
  for (const auto& word : words) {
    if (current.isSolved()) {
      pushCurrentSolutionOnSolutions(current, solutions, ids, onSolution);
      return;
    }
    if (current.canAddWord(word)) {
      current.addWord(word);
      recursiveSearch(words, current, solutions, ids, onSolution);
      current.removeWord(word);
    }
  }
}

} // namespace

void searchSolutions(const WordList& words, Solution& current,
                     SolutionList& solutions,
                     std::unordered_set<std::string>& solutionIds,
                     SolutionCallback onSolution) {
  recursiveSearch(words, current, solutions, solutionIds, onSolution);
}

void writeWords(std::ostream& output, const WordList& words) {
  for (const auto& word : words) {
    output << word.text() << '\n';
  }
}

} // namespace ws
