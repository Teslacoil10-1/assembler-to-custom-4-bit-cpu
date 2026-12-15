#include <array>
#include <cctype>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <expected>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

constexpr std::uint8_t maxInstructions = 16;
constexpr std::string_view Out = "out.hex";

std::optional<int> parse_int(std::string_view s) {

  /* Overview
   *
   * Purpose: converts string_view to int
   *
   * How it works:
   * 1. init val to be used to store the value
   * 2. calculates a pointer 1 char past the end of the string view
   * 3. attempts to convert the chars between s.data and the end to an int while
   *    storing any errors in ec
   * 4. checks if an error occurs or if it stopped early before reaching the
   *    end of a string
   * 5. else return the value
   */

  int val{};
  const char *end = s.data() + s.size();
  auto [ptr, ec] = std::from_chars(s.data(), end, val);

  if (ec != std::errc{} || ptr != end) {
    return std::nullopt;
  }
  return val;
}

enum ExitTypes { Success = 0, Error = 1 };

enum class TokenType : std::uint8_t {
  Load = 0x1,
  Add = 0x2,
  Sub = 0x3,
  Out = 0x4,
  Halt = 0x5
};

struct Token {
  TokenType Type;
  int Value;
  std::size_t line;
};

struct instructionInfo {
  std::string_view mnemonic;
  TokenType type;
  bool takes_operand;
};

alignas(64) constexpr std::array<instructionInfo, 5> instructionLookupTable{
    {{"LOAD", TokenType::Load, true},
     {"ADD", TokenType::Add, true},
     {"SUB", TokenType::Sub, true},
     {"OUT", TokenType::Out, false},
     {"HALT", TokenType::Halt, false}}};

constexpr const instructionInfo *lookup(std::string_view word) {
  for (const auto &item : instructionLookupTable) {
    if (item.mnemonic == word) {
      return &item;
    }
  }
  return nullptr;
}

std::string_view nextWord(std::string_view &line) {

  /* Overview
   *
   * Purpose:
   * Return the next valid word in a string view
   *
   * How it works:
   * 1. removes preceding whitespace
   * 2. measures the length of the word by progressing through the
   *    string view until it detects whitespace
   * 3. creates and returns a substring of this
   *
   * HELPERS:
   * isWhitespace()
   *   description: checks if a character is whitespace by first casting
   *   to an unsigned char to prevent non ASCII chars from causing UB
   */

  const auto isWhitespace = [](const char c) {
    return std::isspace(static_cast<unsigned char>(c)) != 0;
  };

  while (!line.empty() && isWhitespace(line.front())) {
    line.remove_prefix(1);
  }

  auto len{0uz};

  while (len < line.size() && !isWhitespace(line[len])) {
    ++len;
  }

  std::string_view word = line.substr(0, len);
  line.remove_prefix(len);
  return word;
}

class Lexer {
public:
  explicit Lexer(std::string filename) : filename_{std::move(filename)} {
    tokens_.reserve(maxInstructions);
  }

  const auto &get_tokens() const { return this->tokens_; }

  void print_toks() const {
    for (const auto &t : tokens_) {
      std::println("Type: {}\nValue: {}\nLine: {}", ttToStr(t.Type), t.Value,
                   t.line);
    }
  }

  [[nodiscard("Son why are we not handling the error")]]
  std::expected<void, std::string> Lex() {
    using std::ifstream;
    ifstream source{filename_, std::ios::binary |
                                   std::ios::ate}; // ate seeks immediately to
                                                   // the end after opening

    if (!source.is_open()) {
      return std::unexpected("Failed to open file");
    }

    const auto filesize =
        source.tellg(); // current get position (end of file due to ios::ate)

    if (filesize < 0) {
      return std::unexpected("Failed to read file size");
    }

    std::string buffer(static_cast<std::size_t>(filesize),
                       '\0'); // allocate buffer matching file size
    source.seekg(0);          // reset position to beginning of stream

    if (filesize > 0 && !source.read(buffer.data(), filesize)) {
      return std::unexpected("Failed to read file");
    }

    std::string_view remaining{buffer};
    auto lineNo{0uz};

    while (!remaining.empty()) {
      ++lineNo;
      const auto nl = remaining.find('\n'); // find first newline

      // extract a single line and advance remaining past it
      std::string_view line =
          (nl == std::string_view::npos) ? remaining : remaining.substr(0, nl);
      remaining.remove_prefix((nl == std::string_view::npos) ? remaining.size()
                                                             : nl + 1);

      while (true) {
        const std::string_view word = nextWord(line);

        if (word.empty()) {
          break;
        }

        const auto *inst = lookup(word);

        if (!inst) {
          return std::unexpected(std::format(
              "Syntax Error: line {} unexpected token: {}", lineNo, word));
        }

        if (!inst->takes_operand) {
          tokens_.emplace_back(Token{inst->type, 0, lineNo});
          continue;
        }

        const std::string_view operand_sv = nextWord(line);
        if (operand_sv.empty()) {
          return std::unexpected(
              std::format("Syntax Error: line {} {} expects operand", lineNo,
                          inst->mnemonic));
        }
        const auto operand = parse_int(operand_sv);
        if (!operand) {
          return std::unexpected(
              std::format("Syntax Error: line {} invalid {} operand", lineNo,
                          inst->mnemonic));
        }

        tokens_.emplace_back(Token{inst->type, *operand, lineNo});
      }
    }

    return {};
  }

private:
  std::vector<Token> tokens_;
  std::string filename_;

  constexpr std::string_view ttToStr(TokenType tt) const {
    switch (tt) {
    case TokenType::Add:
      return "Add";
    case TokenType::Sub:
      return "Sub";
    case TokenType::Load:
      return "Load";
    case TokenType::Halt:
      return "Halt";
    case TokenType::Out:
      return "Out";
    }
    return "Unknown";
  }
};

class HexEmitter {
public:
  HexEmitter(const std::span<const Token> tokens, std::string out)
      : tokens_{tokens}, out_{std::move(out)} {}

  [[nodiscard("Son why are we not handling the error")]]
  std::expected<void, std::string> emit() const {
    if (tokens_.size() > maxInstructions) {
      return std::unexpected(
          std::format("Error too many tokens MAX: {} CURRENT: {}",
                      maxInstructions, tokens_.size()));
    }

    std::string output;
    output.reserve(tokens_.size() * 5);

    for (const auto &t : tokens_) {
      if (t.Value < 0 || t.Value >= 16) {
        return std::unexpected(
            std::format("Line {}: Number out of bounds 4 bit base 16 range: {}",
                        t.line, t.Value));
      }

      // pack the 4 bit opcode and 4 bit operand into a 16 bit unsigned inty boi
      const std::uint16_t word = (static_cast<std::uint16_t>(t.Type) << 4) |
                                 static_cast<std::uint16_t>(t.Value);
      std::format_to(std::back_inserter(output), "{:04X}\n",
                     word); // format as 4 digit hex into output buffer
    }

    std::ofstream outfile{out_, std::ios::binary};
    if (!outfile) {
      return std::unexpected("Error Failed to create new file");
    }

    outfile.write(output.data(), static_cast<std::streamsize>(output.size()));
    if (!outfile) {
      return std::unexpected("Error Failed to write output file");
    }
    return {};
  }

private:
  std::span<const Token> tokens_;
  std::string out_;
};

int main(int argc, char **argv) {

  if (argc != 2) {
    std::println(stderr, "Invalid arguments usage: ./assembler <filename>");
    return ExitTypes::Error;
  }

  std::string filename{argv[1]};

  // for profiling
  // for (auto i{0uz}; i < 20'000; i++) {
  //   Lexer l{filename};
  //   (void)l.Lex();
  //   HexEmitter h{l.get_tokens(), std::string{Out}};
  //   (void)h.emit();
  // }

  Lexer l{std::move(filename)};
  if (auto res = l.Lex(); !res) {
    std::println(stderr, "{}", res.error());
    return ExitTypes::Error;
  }

  HexEmitter h{l.get_tokens(), std::string{Out}};
  if (auto res = h.emit(); !res) {
    std::println(stderr, "{}", res.error());
    return ExitTypes::Error;
  }

  return ExitTypes::Success;
}
