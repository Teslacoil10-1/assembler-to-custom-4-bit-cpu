#include <charconv>
#include <cstdlib>
#include <expected>
#include <format>
#include <fstream>
#include <iostream>
#include <print>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#define OUT "out.hex"

bool is_int(std::string_view s) {
  int val{};
  const char *end = s.data() + s.size();
  auto [ptr, ec] = std::from_chars(s.data(), end, val);
  return ec == std::errc{} && ptr == end;
}

int to_int(std::string_view s) {
  int val{};
  std::from_chars(s.data(), s.data() + s.size(), val);
  return val;
}

enum ExitTypes { Success = 0, Error = 1 };

enum class TokenType { Load, Add, Sub, Out, Halt };

using TokenValue = std::string;

struct Token {
  TokenType Type;
  TokenValue Value;
};

class Lexer {
public:
  Lexer(std::string_view filename) { filename_ = filename; }

  const auto &get_tokens() const { return this->tokens_; }

  void print_toks() const {
    for (auto &t : tokens_) {

      std::println("Type: {}\nValue: {}", ttToStr(t.Type), t.Value);
    }
  }

  [[nodiscard("Son why are we not handling the error")]] std::expected<
      void, std::string>
  Lex() noexcept {
    using std::ifstream;
    using std::println;
    using std::string;
    ifstream source{string{filename_}};

    if (!source.is_open()) {
      return std::unexpected("Failed to open file");
    }

    std::string line;
    auto lineNo{0uz};

    while (std::getline(source, line)) {
      lineNo++;
      std::vector<string> parts;

      std::istringstream stream{line};
      string word;

      while (stream >> word) {
        parts.emplace_back(std::move(word));
      }

      for (auto i{0uz}; i < parts.size(); i++) {

        if (parts[i] == "ADD") {
          if (i + 1 >= parts.size()) {
            return std::unexpected(std::format(
                "Syntax Error: line {} ADD expects operand", lineNo));
          }

          const auto &operand = parts[i + 1];
          if (!is_int(operand)) {

            return std::unexpected(std::format(
                "Syntax Error: line {} invalid ADD operand", lineNo));
          }

          tokens_.emplace_back(Token{TokenType::Add, operand});
          ++i;
        }

        else if (parts[i] == "SUB") {
          if (i + 1 >= parts.size()) {
            return std::unexpected(std::format(
                "Syntax Error: line {} SUB expects operand", lineNo));
          }

          const auto &operand = parts[i + 1];
          if (!is_int(operand)) {
            return std::unexpected(std::format(
                "Syntax Error: line {} invalid SUB operand", lineNo));
          }

          tokens_.emplace_back(Token{TokenType::Sub, operand});
          ++i;
        } else if (parts[i] == "LOAD") {
          if (i + 1 >= parts.size()) {

            return std::unexpected(std::format(
                "Syntax Error: line {} LOAD expects operand", lineNo));
          }

          const auto &operand = parts[i + 1];
          if (!is_int(operand)) {
            return std::unexpected(std::format(
                "Syntax Error: line {} invalid LOAD operand", lineNo));
          }

          tokens_.emplace_back(Token{TokenType::Load, operand});
          ++i;
        } else if (parts[i] == "HALT") {
          tokens_.emplace_back(Token{TokenType::Halt});
        } else if (parts[i] == "OUT") {
          tokens_.emplace_back(Token{TokenType::Out});
        } else {
          return std::unexpected(
              std::format("Syntax Error: line {} unexpected token: {}...",
                          lineNo, parts[i]));
        }
      }
    }
    return {};
  }

private:
  std::vector<Token> tokens_;
  std::string_view filename_;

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

class HexParser {
public:
  HexParser(const std::span<const Token> tokens, const std::string_view out)
      : tokens_{tokens}, out_{out} {}

  [[nodiscard("Son why are we not handling the error")]] std::expected<
      void, std::string>
  parse() noexcept {
    using std::exit;
    using std::println;
    if (tokens_.size() > 16) {
      return std::unexpected(std::format(
          "Error too many tokens MAX: 16 CURRENT: {}", tokens_.size()));
    }

    std::ofstream outfile{std::string{out_}};

    if (!outfile) {

      return std::unexpected("Error Failed to create new file");
    }

    char base[] = "0000";
    constexpr std::string_view hexDigits = "0123456789ABCDEF";

    for (auto &t : tokens_) {

      std::span<char> hexCode(base, 5);
      hexCode[3] = '0';
      switch (t.Type) {
      case TokenType::Load: {
        const int val = to_int(t.Value);

        if (val < 0 || val >= 16) {
          return std::unexpected(std::format(
              "Number out of bounds 1 bit base 16 range: {}", t.Value));
        }

        hexCode[2] = '1';
        hexCode[3] = hexDigits[val];
      } break;

      case TokenType::Add: {
        const int val = to_int(t.Value);

        if (val < 0 || val >= 16) {

          return std::unexpected(std::format(
              "Number out of bounds 1 bit base 16 range: {}", t.Value));
        }

        hexCode[2] = '2';
        hexCode[3] = hexDigits[val];

      } break;

      case TokenType::Sub: {
        const int val = to_int(t.Value);

        if (val < 0 || val >= 16) {
          return std::unexpected(std::format(
              "Number out of bounds 1 bit base 16 range: {}", t.Value));
        }

        hexCode[2] = '3';
        hexCode[3] = hexDigits[val];

      } break;
      case TokenType::Halt:

        hexCode[2] = '5';
        break;

      case TokenType::Out:
        hexCode[2] = '4';
        break;
      }
      outfile << base << '\n';
    }

    outfile.close();
    return {};
  }

private:
  std::span<const Token> tokens_;
  std::string_view out_;
};

int main(int argc, char **argv) {

  if (argc != 2) {
    std::println(stderr, "Invalid arguaments usage: ./assembler <filename>");
    exit(ExitTypes::Error);
  }

  std::string filename{argv[1]};

  // for profliling
  // for (auto i{0uz}; i < 20'000; i++) {
  //  Lexer l{filename};
  //  l.Lex();
  //  HexParser h{l.get_tokens(), "out.bin"};
  //  h.parse();
  //}

  Lexer l{filename};
  std::ignore = l.Lex().or_else(
      [](const std::string &err) -> std::expected<void, std::string> {
        std::println(stderr, "{}", err);
        exit(ExitTypes::Error);
      });
  HexParser h{l.get_tokens(), OUT};
  std::ignore = h.parse().or_else(
      [](const std::string &err) -> std::expected<void, std::string> {
        std::println(stderr, "{}", err);
        exit(ExitTypes::Error);
      });

  return ExitTypes::Success;
}
