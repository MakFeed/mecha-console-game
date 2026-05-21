#include "json_parser.h"

#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace mech {

bool JsonValue::IsObject() const {
  return type == Type::kObject;
}

bool JsonValue::IsArray() const {
  return type == Type::kArray;
}

bool JsonValue::IsString() const {
  return type == Type::kString;
}

bool JsonValue::IsNumber() const {
  return type == Type::kNumber;
}

bool JsonValue::IsBool() const {
  return type == Type::kBool;
}

const JsonValue::Object& JsonValue::AsObject() const {
  if (!IsObject()) {
    throw std::runtime_error("JSON value is not an object.");
  }
  return object_value;
}

const JsonValue::Array& JsonValue::AsArray() const {
  if (!IsArray()) {
    throw std::runtime_error("JSON value is not an array.");
  }
  return array_value;
}

const std::string& JsonValue::AsString() const {
  if (!IsString()) {
    throw std::runtime_error("JSON value is not a string.");
  }
  return string_value;
}

int JsonValue::AsInt() const {
  if (!IsNumber()) {
    throw std::runtime_error("JSON value is not a number.");
  }
  return static_cast<int>(number_value);
}

bool JsonValue::AsBool() const {
  if (!IsBool()) {
    throw std::runtime_error("JSON value is not a boolean.");
  }
  return bool_value;
}

namespace {

class JsonParser {
 public:
  explicit JsonParser(std::string input) : input_(std::move(input)) {}

  JsonValue Parse() {
    JsonValue value = ParseValue();
    SkipWhitespace();
    if (position_ != input_.size()) {
      throw std::runtime_error("Unexpected characters after JSON document.");
    }
    return value;
  }

 private:
  JsonValue ParseValue() {
    SkipWhitespace();
    if (position_ >= input_.size()) {
      throw std::runtime_error("Unexpected end of JSON.");
    }

    const char current = input_[position_];
    if (current == '{') {
      return ParseObject();
    }
    if (current == '[') {
      return ParseArray();
    }
    if (current == '"') {
      JsonValue value;
      value.type = JsonValue::Type::kString;
      value.string_value = ParseString();
      return value;
    }
    if (current == '-' || std::isdigit(static_cast<unsigned char>(current))) {
      return ParseNumber();
    }
    if (StartsWith("true")) {
      position_ += 4;
      JsonValue value;
      value.type = JsonValue::Type::kBool;
      value.bool_value = true;
      return value;
    }
    if (StartsWith("false")) {
      position_ += 5;
      JsonValue value;
      value.type = JsonValue::Type::kBool;
      value.bool_value = false;
      return value;
    }
    if (StartsWith("null")) {
      position_ += 4;
      JsonValue value;
      value.type = JsonValue::Type::kNull;
      return value;
    }

    throw std::runtime_error("Unsupported JSON value.");
  }

  JsonValue ParseObject() {
    Expect('{');
    JsonValue value;
    value.type = JsonValue::Type::kObject;
    SkipWhitespace();

    if (Peek('}')) {
      ++position_;
      return value;
    }

    while (true) {
      SkipWhitespace();
      const std::string key = ParseString();
      SkipWhitespace();
      Expect(':');
      value.object_value[key] = ParseValue();
      SkipWhitespace();

      if (Peek('}')) {
        ++position_;
        return value;
      }
      Expect(',');
    }
  }

  JsonValue ParseArray() {
    Expect('[');
    JsonValue value;
    value.type = JsonValue::Type::kArray;
    SkipWhitespace();

    if (Peek(']')) {
      ++position_;
      return value;
    }

    while (true) {
      value.array_value.push_back(ParseValue());
      SkipWhitespace();
      if (Peek(']')) {
        ++position_;
        return value;
      }
      Expect(',');
    }
  }

  JsonValue ParseNumber() {
    const std::size_t start = position_;
    if (input_[position_] == '-') {
      ++position_;
    }
    while (position_ < input_.size() &&
           std::isdigit(static_cast<unsigned char>(input_[position_]))) {
      ++position_;
    }
    if (position_ < input_.size() && input_[position_] == '.') {
      ++position_;
      while (position_ < input_.size() &&
             std::isdigit(static_cast<unsigned char>(input_[position_]))) {
        ++position_;
      }
    }

    JsonValue value;
    value.type = JsonValue::Type::kNumber;
    value.number_value = std::strtod(input_.substr(start, position_ - start).c_str(),
                                     nullptr);
    return value;
  }

  std::string ParseString() {
    Expect('"');
    std::string result;

    while (position_ < input_.size()) {
      const char current = input_[position_++];
      if (current == '"') {
        return result;
      }
      if (current == '\\') {
        if (position_ >= input_.size()) {
          throw std::runtime_error("Invalid JSON escape.");
        }
        const char escaped = input_[position_++];
        switch (escaped) {
          case '"':
          case '\\':
          case '/':
            result.push_back(escaped);
            break;
          case 'n':
            result.push_back('\n');
            break;
          case 't':
            result.push_back('\t');
            break;
          case 'r':
            result.push_back('\r');
            break;
          default:
            throw std::runtime_error("Unsupported JSON escape.");
        }
        continue;
      }
      result.push_back(current);
    }

    throw std::runtime_error("Unterminated JSON string.");
  }

  void SkipWhitespace() {
    while (position_ < input_.size() &&
           std::isspace(static_cast<unsigned char>(input_[position_]))) {
      ++position_;
    }
  }

  void Expect(char expected) {
    SkipWhitespace();
    if (position_ >= input_.size() || input_[position_] != expected) {
      throw std::runtime_error("Unexpected JSON token.");
    }
    ++position_;
  }

  bool Peek(char expected) const {
    return position_ < input_.size() && input_[position_] == expected;
  }

  bool StartsWith(const std::string& token) const {
    return input_.compare(position_, token.size(), token) == 0;
  }

  std::string input_;
  std::size_t position_ = 0;
};

}  // namespace

JsonValue ParseJsonFile(const std::string& path) {
  std::ifstream file(path);
  if (!file.is_open()) {
    throw std::runtime_error("Could not open JSON file: " + path);
  }

  std::stringstream buffer;
  buffer << file.rdbuf();
  JsonParser parser(buffer.str());
  return parser.Parse();
}

}  // namespace mech
