#include "text_database.h"

#include <stdexcept>

namespace mech {

TextDatabase TextDatabase::LoadFromFile(const std::string& path) {
  const JsonValue root = ParseJsonFile(path);
  const JsonValue::Object& object = root.AsObject();

  TextDatabase database;
  for (const auto& [key, value] : object) {
    database.texts_[key] = value.AsString();
  }
  return database;
}

const std::string& TextDatabase::Get(const std::string& key) const {
  const auto iterator = texts_.find(key);
  if (iterator == texts_.end()) {
    throw std::runtime_error("Missing text key: " + key);
  }
  return iterator->second;
}

}  // namespace mech
