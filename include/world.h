#ifndef MECH_DUEL_INCLUDE_WORLD_H_
#define MECH_DUEL_INCLUDE_WORLD_H_

#include <string>
#include <unordered_map>
#include <vector>

namespace mech {

enum class ItemKind {
  kConsumable,
  kRangedWeapon,
  kMeleeWeapon,
  kBodyPart,
  kQuest,
};

enum class BodySlot {
  kNone,
  kHead,
  kArm,
  kLegs,
  kCore,
};

struct Item {
  std::string id;
  std::string name;
  std::string description;
  ItemKind kind = ItemKind::kConsumable;
  BodySlot body_slot = BodySlot::kNone;
  int heal = 0;
  int hp_bonus = 0;
  int ranged_damage = 0;
  int ranged_effective_distance = 0;
  int melee_damage = 0;
  int cooldown_turns = 0;
};

enum class EnemyKind {
  kOrganic,
  kMech,
};

struct Enemy {
  std::string id;
  std::string name;
  std::string description;
  EnemyKind kind = EnemyKind::kOrganic;
  int size = 1;
  int hp = 0;
  int max_hp = 0;
  int ranged_damage = 0;
  int ranged_effective_distance = 0;
  int melee_damage = 0;
  int melee_cooldown_turns = 0;
  int repair_amount = 0;
  int repair_charges = 0;
  int current_repair_charges = 0;
  int start_distance = 0;
  int battle_x = 0;
  int battle_y = 0;
  int melee_cooldown = 0;
  bool battle_initialized = false;
  bool scanned = false;
  std::vector<std::string> drops;
  std::string defeat_text;
  bool defeated = false;
};

struct Room {
  std::string id;
  std::string name;
  std::string description;
  std::unordered_map<std::string, std::string> exits;
  std::vector<std::string> items;
  std::string enemy_id;
};

struct Goal {
  std::string room_id;
  std::string item_id;
  std::string enemy_id;
};

struct PlayerConfig {
  std::string start_room_id;
  int max_hp = 0;
};

struct World {
  PlayerConfig player;
  Goal goal;
  std::vector<Item> items;
  std::vector<Enemy> enemies;
  std::vector<Room> rooms;
};

World LoadWorldFromFile(const std::string& path);

}  // namespace mech

#endif  // MECH_DUEL_INCLUDE_WORLD_H_
