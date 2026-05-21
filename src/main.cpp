#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <utility>

#include "game.h"
#include "text_database.h"
#include "world.h"

namespace {

std::string ResolveDataPath(const std::string& relative_path) {
  const std::string direct = relative_path;
  if (std::filesystem::exists(direct)) {
    return direct;
  }

  const std::string parent = "../" + relative_path;
  if (std::filesystem::exists(parent)) {
    return parent;
  }

  throw std::runtime_error("Missing data file: " + relative_path);
}

}  // namespace

int main() {
  try {
    mech::TextDatabase texts =
        mech::TextDatabase::LoadFromFile(ResolveDataPath("data/texts.json"));
    mech::World world =
        mech::LoadWorldFromFile(ResolveDataPath("data/world.json"));
    mech::Game game(std::move(texts), std::move(world));
    game.Run();
  } catch (const std::exception& exception) {
    std::cerr << "Startup error: " << exception.what() << "\n";
    return 1;
  }

  return 0;
}
