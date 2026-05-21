#ifndef MECH_DUEL_INCLUDE_TEXT_DATABASE_H_
#define MECH_DUEL_INCLUDE_TEXT_DATABASE_H_

#include <string>
#include <unordered_map>

#include "json_parser.h"

namespace mech {

class TextDatabase {
 public:
  static TextDatabase LoadFromFile(const std::string& path);

  const std::string& Get(const std::string& key) const;

 private:
  std::unordered_map<std::string, std::string> texts_;
};

}  // namespace mech

#endif  // MECH_DUEL_INCLUDE_TEXT_DATABASE_H_
