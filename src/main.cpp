/*******************************************************************************
This program is designed to generate a grid of unique characters using words
from a text file. The grid is of size SOLUTION_SIZE x 5, where SOLUTION_SIZE is
a constant defined in the program.

The program reads in a list of words from a specified text file, validates them,
and then uses them to construct potential solutions. Each solution is a
collection of words that together contain all unique characters. The words are
scored based on the frequency of their constituent characters in the input file,
and the solutions are scored as the sum of their words' scores.

The program uses a recursive search algorithm to explore all possible
combinations of words to form solutions. It ensures that each solution contains
unique characters and meets the size requirements.
*******************************************************************************/

#include "wordsearch.hpp"

#if defined(__APPLE__)
#include <ApplicationServices/ApplicationServices.h>
#endif
#include <array>
#include <chrono>
#include <cstddef>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <ncurses.h>
#include <sstream>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

using namespace std::chrono;

namespace {

using ws::Solution;
using ws::SolutionList;
using ws::WordList;

struct Options {
  std::string wordsPath;
  std::string resultsPath;
  std::string dupelessPath;
  bool help = false;
};

void printUsage(std::ostream& out, const char* program) {
  out << "Usage: " << program
      << " [options] <words-file> [results-file] [dupeless-file]\n"
      << "\n"
      << "Builds scored 5x5 grids from five letter words that contain no\n"
      << "repeated letters. <words-file> is a whitespace separated word list;\n"
      << "results go to [results-file] (default: timestamped file) and the\n"
      << "validated words to [dupeless-file] when given.\n"
      << "\n"
      << "Options:\n"
      << "  -h, --help  Show this help.\n";
}

int usageError(const std::string& message, const char* program) {
  std::cerr << "error: " << message << '\n';
  printUsage(std::cerr, program);
  return 2;
}

bool parseArgs(int argc, char* argv[], Options& options, std::string& error) {
  std::vector<std::string> positional;
  bool endOfOptions = false;

  for (int i = 1; i < argc; ++i) {
    std::string argument = argv[i];
    if (!endOfOptions && argument == "--") {
      endOfOptions = true;
      continue;
    }
    if (!endOfOptions && (argument == "-h" || argument == "--help")) {
      options.help = true;
      return true;
    }
    if (!endOfOptions && argument.size() > 1 && argument[0] == '-') {
      error = "Unknown option: " + argument;
      return false;
    }
    positional.push_back(argument);
  }

  if (positional.empty()) {
    error = "Missing <words-file> argument.";
    return false;
  }
  if (positional.size() > 3) {
    error = "Too many arguments.";
    return false;
  }

  options.wordsPath = positional[0];
  if (positional.size() > 1) {
    options.resultsPath = positional[1];
  }
  if (positional.size() > 2) {
    options.dupelessPath = positional[2];
  }
  return true;
}

void formatTime(std::string& stamp, bool doDate = true, bool doTime = true) {
  time_t rawtime = 0;
  std::time(&rawtime);
  const struct tm* timeinfo = std::localtime(&rawtime);
  std::array<char, 256> buffer{};

  std::stringstream sst;
  if (doDate) {
    strftime(buffer.data(), buffer.size(), "%Y%m%d", timeinfo);
    sst << buffer.data();
    if (doTime) {
      sst << "T";
    }
  }
  if (doTime) {
    strftime(buffer.data(), buffer.size(), "%H%M%S", timeinfo);
    sst << buffer.data();
  }
  stamp = sst.str();
}

void prependFNwithTS(std::string& stamp, std::string& filePath) {
  const auto position = filePath.find_last_of('/');
  if (position == std::string::npos) {
    filePath = stamp + "-" + filePath;
  } else {
    filePath = filePath.substr(0, position + 1) + stamp + "-" +
               filePath.substr(position + 1);
  }
}

void formatSteadyClockDuration(std::string& durationString,
                               const steady_clock::time_point& start,
                               const steady_clock::time_point& end,
                               bool fancy = false) {
  auto duration = end - start;
  auto durationInSeconds =
      static_cast<long>(duration_cast<seconds>(duration).count());
  const int secsInDay = 86'400;
  const int secsInHour = 3'600;
  const long days = durationInSeconds / secsInDay;
  durationInSeconds -= days * secsInDay;
  const long hours = durationInSeconds / secsInHour;
  durationInSeconds -= hours * secsInHour;
  const long mins = durationInSeconds / 60;
  durationInSeconds -= mins * 60;

  std::stringstream sst;
  if (!fancy) {
    sst << days << 'd' << std::setw(2) << std::setfill('0') << hours << ':'
        << std::setw(2) << mins << ':' << std::setw(2) << durationInSeconds;
  } else {
    sst << "Job took ";
    if (days > 0) {
      sst << days << " day" << (days > 1 ? "s " : " ");
    }
    if (hours > 0) {
      sst << hours << " hour" << (hours > 1 ? "s " : " ");
    }
    if (mins > 0) {
      sst << mins << " minute" << (mins > 1 ? "s and " : " and ");
    }
    sst << durationInSeconds << " second"
        << (durationInSeconds == 1 ? "." : "s.");
  }
  durationString = sst.str();
}

void writeWordsWithoutDupeLetters(const std::string& filePath,
                                  const WordList& words) {
  std::ofstream outputFile(filePath);
  if (!outputFile.is_open()) {
    std::string stamp;
    formatTime(stamp);
    std::cerr << stamp << " \tFailed to open " << filePath << ".\n";
    return;
  }

  ws::writeWords(outputFile, words);
  outputFile.close();

  std::string stamp;
  formatTime(stamp);
  std::cout << stamp << " \t" << words.size()
            << " Strings written to file successfully.\n";
}

void writeResultsToStorage(const SolutionList& solutions,
                           const std::vector<unsigned long>& durations,
                           const std::string& filePath) {
  std::ofstream ofx(filePath);
  for (std::size_t i = 0; i < solutions.size(); ++i) {
    const unsigned long duration = i < durations.size() ? durations[i] : 0;
    ofx << solutions[i].format(duration) << '\n';
  }
  ofx << '\n';
}

void termination(const steady_clock::time_point& startTime,
                 const SolutionList& solutions,
                 const std::vector<unsigned long>& durations,
                 std::string resultsPath) {
  std::string stamp;
  if (resultsPath.empty()) {
    formatTime(stamp);
    resultsPath = stamp + "results.txt";
  }
  writeResultsToStorage(solutions, durations, resultsPath);

  const auto stopTime = steady_clock::now();
  std::string durationString;
  formatSteadyClockDuration(durationString, startTime, stopTime, true);
  formatTime(stamp);
  std::cout << '\n' << stamp << " \t" << durationString << '\n';

  formatTime(stamp);
  std::cout << stamp << " \tString search complete. Solutions identified: "
            << solutions.size() << ".\n";
}

} // namespace

/********************************************************************************
 main
 gets: argc, argv
 returns: int
 objective: read the word list, search for grids, report the results.
 ********************************************************************************/
int main(int argc, char* argv[]) {
  Options options;
  std::string error;
  if (!parseArgs(argc, argv, options, error)) {
    return usageError(error, argv[0]);
  }
  if (options.help) {
    printUsage(std::cout, argv[0]);
    return 0;
  }

  auto startTime = steady_clock::now();
  std::string stamp;
  formatTime(stamp);
  std::cout << stamp << " \tStarting solve. This will take some time.\n";

  std::ifstream input(options.wordsPath);
  if (!input.is_open()) {
    formatTime(stamp);
    std::cerr << stamp << " \t" << options.wordsPath << " did not open.\n";
    return 1;
  }

  WordList words;
  ws::FrequencyMap frequencies;
  const ws::LoadStats stats =
      ws::readWords(input, std::cerr, words, frequencies);
  input.close();

  formatTime(stamp);
  std::cout << stamp << " \tLines read: " << stats.linesRead
            << " \tValidation errors: " << stats.rejected
            << " \tsolutionSize unique letter words kept: " << words.size()
            << '\n';

  if (words.empty()) {
    return 42;
  }

  if (!options.dupelessPath.empty()) {
    formatTime(stamp);
    prependFNwithTS(stamp, options.dupelessPath);
    writeWordsWithoutDupeLetters(options.dupelessPath, words);
  }

  Solution currentSolution; // temporary workspace
  SolutionList solutions;
  std::vector<unsigned long> durations;
  std::unordered_set<std::string> solutionIds;

  ws::searchSolutions(
      words, currentSolution, solutions, solutionIds,
      [&durations, startTime](const Solution& solution, std::size_t index) {
        const auto elapsed =
            duration_cast<milliseconds>(steady_clock::now() - startTime)
                .count();
        const auto duration = static_cast<unsigned long>(elapsed);
        durations.push_back(duration);
        std::string solutionStamp;
        formatTime(solutionStamp);
        std::cout << solutionStamp << std::setw(7) << std::right << index
                  << ". " << solution.format(duration) << '\n';
      });

  termination(startTime, solutions, durations, options.resultsPath);
  return 0;
}
