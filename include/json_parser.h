#ifndef MECH_DUEL_INCLUDE_JSON_PARSER_H_
#define MECH_DUEL_INCLUDE_JSON_PARSER_H_

#include <map>
#include <string>
#include <vector>

namespace mech {

struct JsonValue {
  enum class Type {
    kNull,
    kBool,
    kNumber,
    kString,
    kArray,
    kObject,
  };

  using Array = std::vector<JsonValue>;
  using Object = std::map<std::string, JsonValue>;

  Type type = Type::kNull;
  bool bool_value = false;
  double number_value = 0.0;
  std::string string_value;
  Array array_value;
  Object object_value;

  bool IsObject() const;
  bool IsArray() const;
  bool IsString() const;
  bool IsNumber() const;
  bool IsBool() const;

  const Object& AsObject() const;
  const Array& AsArray() const;
  const std::string& AsString() const;
  int AsInt() const;
  bool AsBool() const;
};

JsonValue ParseJsonFile(const std::string& path);

}  // namespace mech

#endif  // MECH_DUEL_INCLUDE_JSON_PARSER_H_
