  #include "game.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace mech {

namespace {

std::string Colorize(const std::string& text, const char* color) {
  return text;
}

std::string SignedValue(int value) {
  return (value >= 0 ? "+" : "") + std::to_string(value);
}

}  // namespace

Game::Game(TextDatabase text_database, World world)
    : text_database_(std::move(text_database)),
      world_(std::move(world)),
      current_room_id_(world_.player.start_room_id) {
  player_.base_max_hp = world_.player.max_hp;
  player_.hp = world_.player.max_hp;
  if (FindItemById("plasma cutter") != nullptr) {
    player_.inventory.push_back("plasma cutter");
    player_.equipped_melee_id = "plasma cutter";
  }
}

void Game::Run() {
  PrintIntro();
  BeginCombatIfNeeded();
  DescribeCurrentRoom();

  while (!won_ && !quit_ && player_.hp > 0) {
    std::cout << "\n" << text_database_.Get("prompt") << " ";
    std::string input;
    if (!std::getline(std::cin, input)) {
      quit_ = true;
      break;
    }
    HandleCommand(input);
  }

  if (won_) {
    std::cout << text_database_.Get("victory") << "\n";
  } else if (player_.hp <= 0) {
    std::cout << text_database_.Get("defeat") << "\n";
  } else {
    std::cout << text_database_.Get("quit_text") << "\n";
  }
}

void Game::PrintIntro() const {
  std::cout << text_database_.Get("title") << "\n";
  std::cout << text_database_.Get("intro") << "\n\n";
  PrintHelp();
}

void Game::PrintHud() const {
  const std::string hp_text = text_database_.Get("hud_hp") + " " +
                              std::to_string(player_.hp) + "/" +
                              std::to_string(CurrentMaxHp());
  std::cout << Colorize(hp_text, "");
  const Item* ranged = EquippedRangedWeapon();
  if (ranged != nullptr) {
    std::cout << " | " << Colorize(text_database_.Get("hud_ranged"), "") << " "
              << ItemDisplayName(*ranged);
  }
  const Item* melee = EquippedMeleeWeapon();
  std::cout << " | " << Colorize(text_database_.Get("hud_melee"), "") << " ";
  if (melee == nullptr) {
    std::cout << "none";
  } else {
    std::cout << ItemDisplayName(*melee) << " "
              << "CHARGE " << PlayerMeleeCharge() << "/"
              << CurrentMeleeCooldownMax();
    if (IsPlayerMeleeReady()) {
      std::cout << " READY!";
    }
  }
  std::cout << "\n";
}

void Game::DescribeCurrentRoom() const {
  const Room* room = CurrentRoom();
  if (room == nullptr) {
    throw std::runtime_error("Current room not found.");
  }

  PrintHud();
  std::cout << "\n[" << room->name << "]\n";
  std::cout << room->description << "\n";

  if (!room->items.empty()) {
    std::cout << text_database_.Get("items_here") << " ";
    for (std::size_t i = 0; i < room->items.size(); ++i) {
      const Item* item = FindItemById(room->items[i]);
      std::cout << (item == nullptr ? room->items[i]
                                    : ItemDisplayName(*item));
      if (i + 1 < room->items.size()) {
        std::cout << ", ";
      }
    }
    std::cout << "\n";
  }

  if (CurrentRoomHasLivingEnemy()) {
    PrintEncounter();
  }

  if (!room->exits.empty()) {
    std::cout << text_database_.Get("exits") << " ";
    bool first = true;
    for (const auto& [direction, destination] : room->exits) {
      if (!first) {
        std::cout << ", ";
      }
      first = false;
      std::cout << direction;
    }
    std::cout << "\n";
  }
}

void Game::PrintStatus() const {
  PrintHud();
  std::cout << text_database_.Get("status_hp") << " " << player_.hp << "/"
            << CurrentMaxHp() << "\n";
  std::cout << text_database_.Get("status_ranged") << " " << CurrentRangedDamage()
            << " @ " << CurrentRangedEffectiveDistance() << "\n";
  std::cout << text_database_.Get("status_melee") << " " << CurrentMeleeDamage()
            << "\n";
  std::cout << text_database_.Get("status_player_melee_ready") << " "
            << (IsPlayerMeleeReady() ? text_database_.Get("ready_yes")
                                     : text_database_.Get("ready_no"))
            << "\n";
  std::cout << text_database_.Get("status_player_melee_cooldown") << " ";
  if (EquippedMeleeWeapon() == nullptr) {
    std::cout << "none\n";
  } else {
    std::cout << PlayerMeleeCharge() << "/" << CurrentMeleeCooldownMax() << " "
              << text_database_.Get("turns_suffix") << "\n";
  }

  const BodySlot slots[] = {BodySlot::kHead, BodySlot::kArm, BodySlot::kLegs,
                            BodySlot::kCore};
  for (BodySlot slot : slots) {
    const Item* part = AttachedBodyPart(slot);
    std::cout << text_database_.Get("status_slot_prefix") << " " << SlotName(slot)
              << ": " << EquippedItemName(part);
    if (part != nullptr) {
      std::cout << " (" << ItemStatsText(*part) << ")";
    }
    std::cout << "\n";
  }

  if (CurrentRoomHasLivingEnemy()) {
    const Enemy* enemy = CurrentEnemy();
    std::cout << text_database_.Get("status_enemy_hp") << " " << enemy->hp << "/"
              << enemy->max_hp << "\n";
    std::cout << text_database_.Get("status_distance") << " " << DistanceToEnemy()
              << " (" << DirectionToEnemy() << ")\n";
    std::cout << text_database_.Get("status_enemy_range") << " "
              << enemy->ranged_effective_distance << "\n";
    if (enemy->kind == EnemyKind::kMech) {
      std::cout << text_database_.Get("status_enemy_melee_ready") << " "
                << (IsEnemyMeleeReady() ? text_database_.Get("ready_yes")
                                        : text_database_.Get("ready_no"))
                << "\n";
      std::cout << text_database_.Get("status_enemy_melee_cooldown") << " "
                << EnemyMeleeCharge() << "/" << enemy->melee_cooldown_turns << " "
                << text_database_.Get("turns_suffix") << "\n";
    }
    PrintCombatDiagram();
  }
}

void Game::PrintInventory() const {
  PrintHud();
  if (player_.inventory.empty()) {
    std::cout << text_database_.Get("inventory_empty") << "\n";
    return;
  }

  std::cout << text_database_.Get("inventory_label") << "\n";
  for (const std::string& item_id : player_.inventory) {
    const Item* item = FindItemById(item_id);
    if (item == nullptr) {
      continue;
    }
    std::cout << "- " << ItemDisplayName(*item);
    if (item->kind == ItemKind::kRangedWeapon) {
      std::cout << " " << CompareRangedWeapon(*item);
    } else if (item->kind == ItemKind::kMeleeWeapon) {
      std::cout << " " << CompareMeleeWeapon(*item);
    } else if (item->kind == ItemKind::kBodyPart) {
      std::cout << " " << CompareBodyPart(*item);
    }
    std::cout << "\n";
  }
}

void Game::PrintHelp() const {
  std::cout << text_database_.Get("help") << "\n";
}

void Game::ScanEnemy() {
  Enemy* enemy = CurrentEnemy();
  if (enemy == nullptr || enemy->defeated) {
    std::cout << text_database_.Get("nothing_to_attack") << "\n";
    return;
  }

  enemy->scanned = true;
  std::cout << text_database_.Get("scan_prefix") << " " << enemy->name << "\n";
  std::cout << text_database_.Get("scan_weapon_prefix") << " D"
            << enemy->ranged_damage << "_R"
            << enemy->ranged_effective_distance << "\n";
  if (enemy->kind == EnemyKind::kMech) {
    std::cout << text_database_.Get("scan_melee_prefix") << " D"
              << enemy->melee_damage << "_R1_C"
              << enemy->melee_cooldown_turns << "\n";
  }

  std::cout << text_database_.Get("scan_drops_prefix") << " ";
  bool first = true;
  for (const std::string& drop_id : enemy->drops) {
    const Item* item = FindItemById(drop_id);
    if (item == nullptr) {
      continue;
    }
    if (item->kind != ItemKind::kRangedWeapon && item->kind != ItemKind::kBodyPart &&
        item->kind != ItemKind::kMeleeWeapon) {
      continue;
    }
    if (!first) {
      std::cout << ", ";
    }
    first = false;
    std::cout << ItemDisplayName(*item);
  }
  if (first) {
    std::cout << text_database_.Get("scan_none");
  }
  std::cout << "\n";
}

void Game::HandleCommand(const std::string& input) {
  const std::string normalized = Normalize(input);
  if (normalized.empty()) {
    std::cout << text_database_.Get("unknown_command") << "\n";
    return;
  }

  bool handled_as_combat = false;
  if (CurrentRoomHasLivingEnemy()) {
    const CombatTurn combat_turn = ParseCombatTurn(normalized, &handled_as_combat);
    if (handled_as_combat) {
      ResolveCombatTurn(combat_turn);
      return;
    }
  }

  const std::vector<std::string> words = SplitWords(normalized);
  const std::string& command = words.front();

  if (command == "help") {
    PrintHelp();
    return;
  }
  if (command == "look") {
    DescribeCurrentRoom();
    return;
  }
  if (command == "status") {
    PrintStatus();
    return;
  }
  if (command == "inventory") {
    PrintInventory();
    return;
  }
  if (command == "scan") {
    ScanEnemy();
    return;
  }
  if (command == "quit") {
    quit_ = true;
    return;
  }

  if (words.size() < 2) {
    std::cout << text_database_.Get("unknown_command") << "\n";
    return;
  }

  std::string argument = words[1];
  for (std::size_t i = 2; i < words.size(); ++i) {
    argument += " " + words[i];
  }

  if (command == "go") {
    MovePlayer(argument);
    return;
  }
  if (command == "take") {
    TakeItem(argument);
    return;
  }
  if (command == "use") {
    UseItem(argument);
    return;
  }
  if (command == "equip") {
    EquipItem(argument);
    return;
  }
  if (command == "attach") {
    EquipItem(argument);
    return;
  }

  std::cout << text_database_.Get("unknown_command") << "\n";
}

void Game::MovePlayer(const std::string& direction) {
  if (CurrentRoomHasLivingEnemy()) {
    std::cout << text_database_.Get("enemy_blocks_exit") << "\n";
    return;
  }

  Room* room = CurrentRoom();
  const auto exit = room->exits.find(direction);
  if (exit == room->exits.end()) {
    std::cout << text_database_.Get("no_exit") << "\n";
    return;
  }

  current_room_id_ = exit->second;
  BeginCombatIfNeeded();
  DescribeCurrentRoom();
}

void Game::TakeItem(const std::string& item_name) {
  if (CurrentRoomHasLivingEnemy()) {
    std::cout << text_database_.Get("enemy_too_close") << "\n";
    return;
  }

  Room* room = CurrentRoom();
  if (item_name == "all") {
    if (room->items.empty()) {
      std::cout << text_database_.Get("item_missing") << "\n";
      return;
    }
    while (!room->items.empty()) {
      const std::string item_id = room->items.front();
      player_.inventory.push_back(item_id);
      const Item* item = FindItemById(item_id);
      std::cout << text_database_.Get("take_prefix") << " "
                << (item == nullptr ? item_id : ItemDisplayName(*item)) << ".\n";
      room->items.erase(room->items.begin());
    }
    return;
  }

  const int item_index = FindRoomItemIndex(item_name);
  if (item_index < 0) {
    std::cout << text_database_.Get("item_missing") << "\n";
    return;
  }

  player_.inventory.push_back(room->items[item_index]);
  const Item* item = FindItemById(room->items[item_index]);
  std::cout << text_database_.Get("take_prefix") << " "
            << (item == nullptr ? room->items[item_index]
                                : ItemDisplayName(*item))
            << ".\n";
  room->items.erase(room->items.begin() + item_index);
}

void Game::EquipItem(const std::string& item_name) {
  const int inventory_index = FindInventoryIndex(item_name);
  if (inventory_index < 0) {
    std::cout << text_database_.Get("item_not_in_inventory") << "\n";
    return;
  }

  const Item* item = FindItemById(player_.inventory[inventory_index]);
  if (item == nullptr) {
    std::cout << text_database_.Get("item_not_in_inventory") << "\n";
    return;
  }

  if (item->kind == ItemKind::kRangedWeapon) {
    std::cout << CompareRangedWeapon(*item) << "\n";
    player_.equipped_ranged_id = item->id;
    std::cout << text_database_.Get("equip_ranged_prefix") << " "
              << ItemDisplayName(*item) << ".\n";
    return;
  }
  if (item->kind == ItemKind::kMeleeWeapon) {
    std::cout << CompareMeleeWeapon(*item) << "\n";
    player_.equipped_melee_id = item->id;
    std::cout << text_database_.Get("equip_melee_prefix") << " "
              << ItemDisplayName(*item) << ".\n";
    return;
  }
  if (item->kind == ItemKind::kBodyPart) {
    std::cout << CompareBodyPart(*item) << "\n";
    const int old_max_hp = CurrentMaxHp();
    player_.body_parts[item->body_slot] = item->id;
    const int new_max_hp = CurrentMaxHp();
    player_.hp = std::min(new_max_hp, player_.hp + std::max(0, new_max_hp - old_max_hp));
    std::cout << text_database_.Get("attach_prefix") << " " << ItemDisplayName(*item) << " -> "
              << SlotName(item->body_slot) << ".\n";
    return;
  }

  std::cout << text_database_.Get("cannot_equip_item") << "\n";
}

void Game::UseItem(const std::string& item_name) {
  const int inventory_index = FindInventoryIndex(item_name);
  if (inventory_index < 0) {
    std::cout << text_database_.Get("item_not_in_inventory") << "\n";
    return;
  }

  const Item* item = FindItemById(player_.inventory[inventory_index]);
  if (item == nullptr) {
    std::cout << text_database_.Get("item_not_in_inventory") << "\n";
    return;
  }

  if (item->kind == ItemKind::kConsumable && item->heal > 0) {
    const int old_hp = player_.hp;
    player_.hp = std::min(CurrentMaxHp(), player_.hp + item->heal);
    std::cout << text_database_.Get("heal_prefix") << " " << item->name << ". "
              << text_database_.Get("heal_result") << " " << old_hp << " -> "
              << player_.hp << "\n";
    player_.inventory.erase(player_.inventory.begin() + inventory_index);
    return;
  }

  if (item->id == world_.goal.item_id &&
      current_room_id_ == world_.goal.room_id &&
      (CurrentEnemy() == nullptr || CurrentEnemy()->defeated)) {
    won_ = true;
    std::cout << text_database_.Get("goal_used") << "\n";
    return;
  }

  std::cout << text_database_.Get("cannot_use_here") << "\n";
}

void Game::BeginCombatIfNeeded() {
  Enemy* enemy = CurrentEnemy();
  if (enemy == nullptr || enemy->defeated || enemy->battle_initialized) {
    return;
  }

  enemy->battle_x = 0;
  enemy->battle_y = enemy->start_distance;
  enemy->melee_cooldown = 0;
  enemy->current_repair_charges = enemy->repair_charges;
  enemy->battle_initialized = true;
  player_.melee_cooldown = 0;
}

void Game::ResolveCombatTurn(const CombatTurn& player_turn) {
  Enemy* enemy = CurrentEnemy();
  if (enemy == nullptr || enemy->defeated) {
    std::cout << text_database_.Get("nothing_to_attack") << "\n";
    return;
  }

  const CombatTurn enemy_turn = ChooseEnemyCombatTurn();
  std::cout << text_database_.Get("combat_actions") << " "
            << text_database_.Get("player_actor") << " "
            << CombatTurnName(player_turn) << ", " << enemy->name << " "
            << CombatTurnName(enemy_turn) << ".\n";

  const auto player_delta = MovementDeltaForPlayer(player_turn.action);
  const auto enemy_delta = MovementDeltaForEnemy(enemy_turn.action);
  enemy->battle_x += enemy_delta.first - player_delta.first;
  enemy->battle_y += enemy_delta.second - player_delta.second;

  const int distance = DistanceToEnemy();
  int damage_to_enemy = 0;
  int damage_to_player = 0;
  int player_heal = 0;
  int enemy_heal = 0;

  if (player_turn.action == CombatAction::kHeal) {
    const int heal_index = FindHealingItemIndex();
    if (heal_index >= 0) {
      const Item* item = FindItemById(player_.inventory[heal_index]);
      player_heal = item == nullptr ? 0 : item->heal;
      if (item != nullptr) {
        std::cout << text_database_.Get("player_heal_start") << " " << item->name
                  << ".\n";
      }
      player_.inventory.erase(player_.inventory.begin() + heal_index);
    } else {
      std::cout << text_database_.Get("no_heal_items") << "\n";
    }
  }

  if (enemy_turn.action == CombatAction::kHeal && enemy->current_repair_charges > 0) {
    enemy_heal = enemy->repair_amount;
    --enemy->current_repair_charges;
    std::cout << enemy->name << " " << text_database_.Get("enemy_heal_start")
              << "\n";
  }

  if (player_turn.use_melee) {
    if (IsPlayerMeleeReady()) {
      if (distance <= 1) {
        damage_to_enemy += CurrentMeleeDamage();
        std::cout << text_database_.Get("player_melee_hits") << " "
                  << CurrentMeleeDamage() << ".\n";
      } else {
        std::cout << text_database_.Get("player_melee_miss") << "\n";
      }
      player_.melee_cooldown = CurrentMeleeCooldownMax();
    } else {
      std::cout << text_database_.Get("player_melee_not_ready") << "\n";
    }
  }

  if (enemy_turn.use_melee) {
    if (IsEnemyMeleeReady()) {
      if (distance <= 1) {
        damage_to_player += enemy->melee_damage;
        std::cout << enemy->name << " " << text_database_.Get("enemy_melee_hits")
                  << " " << enemy->melee_damage << ".\n";
      } else {
        std::cout << enemy->name << " " << text_database_.Get("enemy_melee_miss")
                  << "\n";
      }
      enemy->melee_cooldown = enemy->melee_cooldown_turns;
    } else {
      std::cout << enemy->name << " "
                << text_database_.Get("enemy_melee_not_ready") << "\n";
    }
  }

  const bool player_moved = IsMovementAction(player_turn.action);
  const bool enemy_moved = IsMovementAction(enemy_turn.action);

  if (player_moved && EquippedRangedWeapon() != nullptr) {
    const int shot_damage = ComputeRangedDamage(
        CurrentRangedDamage(), CurrentRangedEffectiveDistance(), distance);
    if (shot_damage > 0) {
      damage_to_enemy += shot_damage;
      std::cout << text_database_.Get("player_ranged_hits") << " " << shot_damage
                << ".\n";
    } else {
      std::cout << text_database_.Get("player_ranged_bounce") << "\n";
    }
  }

  if (enemy_moved) {
    const int shot_damage = ComputeRangedDamage(
        enemy->ranged_damage, enemy->ranged_effective_distance, distance);
    if (shot_damage > 0) {
      damage_to_player += shot_damage;
      std::cout << enemy->name << " " << text_database_.Get("enemy_ranged_hits")
                << " " << shot_damage << ".\n";
    } else {
      std::cout << enemy->name << " " << text_database_.Get("enemy_ranged_bounce")
                << "\n";
    }
  }

  enemy->hp =
      std::max(0, std::min(enemy->max_hp, enemy->hp - damage_to_enemy + enemy_heal));
  player_.hp = std::max(
      0, std::min(CurrentMaxHp(), player_.hp - damage_to_player + player_heal));

  PrintHud();
  std::cout << text_database_.Get("combat_range_now") << " " << DistanceToEnemy()
            << " (" << DirectionToEnemy() << ")\n";
  std::cout << text_database_.Get("status_enemy_hp") << " " << enemy->hp << "/"
            << enemy->max_hp << "\n";
  PrintCombatDiagram();

  if (enemy->hp == 0) {
    enemy->defeated = true;
    Room* room = CurrentRoom();
    for (const std::string& drop_id : enemy->drops) {
      room->items.push_back(drop_id);
    }
    std::cout << enemy->defeat_text << "\n";
    if (!enemy->drops.empty()) {
      std::cout << text_database_.Get("drops_prefix") << " ";
      for (std::size_t i = 0; i < enemy->drops.size(); ++i) {
        const Item* item = FindItemById(enemy->drops[i]);
        std::cout << (item == nullptr ? enemy->drops[i]
                                      : ItemDisplayName(*item));
        if (i + 1 < enemy->drops.size()) {
          std::cout << ", ";
        }
      }
      std::cout << "\n";
    }
  }

  AdvanceCombatCooldowns(enemy);
}

Game::CombatTurn Game::ParseCombatTurn(const std::string& input,
                                       bool* handled) const {
  *handled = true;
  CombatTurn turn;
  const std::vector<std::string> words = SplitWords(input);
  if (words.empty()) {
    *handled = false;
    return turn;
  }

  const std::string& first = words[0];
  if (first == "wait" || first == "stay") {
    turn.action = CombatAction::kWait;
  } else if (first == "forward") {
    turn.action = CombatAction::kForward;
  } else if (first == "back") {
    turn.action = CombatAction::kBack;
  } else if (first == "left") {
    turn.action = CombatAction::kLeft;
  } else if (first == "right") {
    turn.action = CombatAction::kRight;
  } else if (first == "heal") {
    turn.action = CombatAction::kHeal;
  } else if (first == "melee") {
    turn.action = CombatAction::kWait;
    turn.use_melee = true;
  } else {
    *handled = false;
    return turn;
  }

  if (words.size() >= 2) {
    if (words[1] == "melee" &&
        (IsMovementAction(turn.action) || turn.action == CombatAction::kWait)) {
      turn.use_melee = true;
    } else {
      *handled = false;
    }
  }

  return turn;
}

Game::CombatTurn Game::ChooseEnemyCombatTurn() const {
  const Enemy* enemy = CurrentEnemy();
  const int distance = DistanceToEnemy();
  CombatTurn turn;

  if (enemy->hp <= enemy->repair_amount && enemy->current_repair_charges > 0) {
    turn.action = CombatAction::kHeal;
    return turn;
  }

  if (enemy->kind == EnemyKind::kMech && IsEnemyMeleeReady()) {
    if (distance <= 1 && !IsPlayerMeleeReady()) {
      turn.action = CombatAction::kWait;
      turn.use_melee = true;
      return turn;
    }
    if (distance <= 1 && IsPlayerMeleeReady()) {
      if (enemy->battle_x == 0) {
        turn.action = CombatAction::kBack;
      } else if (enemy->battle_x > 0) {
        turn.action = CombatAction::kRight;
      } else {
        turn.action = CombatAction::kLeft;
      }
      return turn;
    }
  }

  if (enemy->kind == EnemyKind::kMech && IsPlayerMeleeReady() && distance <= 1) {
    if (enemy->battle_x == 0) {
      turn.action = CombatAction::kBack;
    } else if (enemy->battle_x > 0) {
      turn.action = CombatAction::kRight;
    } else {
      turn.action = CombatAction::kLeft;
    }
    return turn;
  }

  if (distance > enemy->ranged_effective_distance) {
    turn.action = CombatAction::kForward;
    return turn;
  }
  if (distance < enemy->ranged_effective_distance) {
    turn.action = CombatAction::kBack;
    return turn;
  }

  CombatTurn best_turn;
  int best_score = -1000000;
  const CombatAction candidates[] = {
      CombatAction::kWait, CombatAction::kLeft, CombatAction::kRight,
      CombatAction::kForward, CombatAction::kBack};
  for (CombatAction action : candidates) {
    CombatTurn candidate;
    candidate.action = action;
    const int score = ScoreEnemyTurn(candidate);
    if (score > best_score) {
      best_score = score;
      best_turn = candidate;
    }
  }
  return best_turn;
}

std::pair<int, int> Game::MovementDeltaForPlayer(CombatAction action) const {
  switch (action) {
    case CombatAction::kForward:
      return {0, 1};
    case CombatAction::kBack:
      return {0, -1};
    case CombatAction::kLeft:
      return {-1, 0};
    case CombatAction::kRight:
      return {1, 0};
    case CombatAction::kWait:
    case CombatAction::kHeal:
      return {0, 0};
  }
  return {0, 0};
}

std::pair<int, int> Game::MovementDeltaForEnemy(CombatAction action) const {
  switch (action) {
    case CombatAction::kForward:
      return {0, -1};
    case CombatAction::kBack:
      return {0, 1};
    case CombatAction::kLeft:
      return {1, 0};
    case CombatAction::kRight:
      return {-1, 0};
    case CombatAction::kWait:
    case CombatAction::kHeal:
      return {0, 0};
  }
  return {0, 0};
}

int Game::ComputeRangedDamage(int base_damage, int effective_distance,
                              int actual_distance) const {
  if (base_damage <= 0 || effective_distance <= 0) {
    return 0;
  }
  if (actual_distance > effective_distance) {
    return 0;
  }
  if (actual_distance == effective_distance) {
    return base_damage;
  }
  return std::max(1, base_damage - (effective_distance - actual_distance));
}

int Game::FindHealingItemIndex() const {
  for (std::size_t i = 0; i < player_.inventory.size(); ++i) {
    const Item* item = FindItemById(player_.inventory[i]);
    if (item != nullptr && item->kind == ItemKind::kConsumable && item->heal > 0) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

bool Game::IsMovementAction(CombatAction action) const {
  return action == CombatAction::kForward || action == CombatAction::kBack ||
         action == CombatAction::kLeft || action == CombatAction::kRight;
}

bool Game::IsPlayerMeleeReady() const {
  return EquippedMeleeWeapon() != nullptr && player_.melee_cooldown == 0;
}

bool Game::IsEnemyMeleeReady() const {
  const Enemy* enemy = CurrentEnemy();
  return enemy != nullptr && enemy->kind == EnemyKind::kMech &&
         enemy->melee_damage > 0 && enemy->melee_cooldown == 0;
}

int Game::PlayerMeleeCooldownTurns() const {
  return player_.melee_cooldown;
}

int Game::EnemyMeleeCooldownTurns() const {
  const Enemy* enemy = CurrentEnemy();
  return enemy == nullptr ? 0 : enemy->melee_cooldown;
}

int Game::PlayerMeleeCharge() const {
  const int max_charge = CurrentMeleeCooldownMax();
  if (max_charge <= 0) {
    return 0;
  }
  return std::max(0, max_charge - player_.melee_cooldown);
}

int Game::EnemyMeleeCharge() const {
  const Enemy* enemy = CurrentEnemy();
  if (enemy == nullptr || enemy->melee_cooldown_turns <= 0) {
    return 0;
  }
  return std::max(0, enemy->melee_cooldown_turns - enemy->melee_cooldown);
}

void Game::AdvanceCombatCooldowns(Enemy* enemy) {
  if (player_.melee_cooldown > 0) {
    --player_.melee_cooldown;
  }
  if (enemy != nullptr && enemy->melee_cooldown > 0) {
    --enemy->melee_cooldown;
  }
}

int Game::DistanceAfterTurn(CombatAction player_action,
                            CombatAction enemy_action) const {
  const Enemy* enemy = CurrentEnemy();
  if (enemy == nullptr) {
    return 0;
  }
  const auto player_delta = MovementDeltaForPlayer(player_action);
  const auto enemy_delta = MovementDeltaForEnemy(enemy_action);
  const int next_x = enemy->battle_x + enemy_delta.first - player_delta.first;
  const int next_y = enemy->battle_y + enemy_delta.second - player_delta.second;
  return DistanceToEnemyAt(next_x, next_y, enemy->size);
}

int Game::ScoreEnemyTurn(const CombatTurn& turn) const {
  const Enemy* enemy = CurrentEnemy();
  if (enemy == nullptr) {
    return -1000000;
  }

  const auto enemy_delta = MovementDeltaForEnemy(turn.action);
  const int next_x = enemy->battle_x + enemy_delta.first;
  const int next_y = enemy->battle_y + enemy_delta.second;
  const int next_distance = DistanceToEnemyAt(next_x, next_y, enemy->size);

  int score = 0;
  score -= std::abs(next_distance - enemy->ranged_effective_distance) * 10;
  score -= std::abs(next_x) * 2;
  if (enemy->kind == EnemyKind::kMech && IsPlayerMeleeReady() && next_distance <= 1) {
    score -= 80;
  }
  if (enemy->kind == EnemyKind::kMech && IsEnemyMeleeReady() && !IsPlayerMeleeReady() &&
      next_distance <= 1) {
    score += 45;
  }
  if (turn.action == CombatAction::kLeft || turn.action == CombatAction::kRight) {
    score += 8;
  }
  if (turn.action == CombatAction::kWait) {
    score -= 5;
  }
  if (next_distance == 0) {
    score -= 20;
  }
  if (next_y < 0) {
    score -= 12;
  }
  return score;
}

void Game::PrintCombatDiagram() const {
  const Enemy* enemy = CurrentEnemy();
  if (enemy == nullptr || enemy->defeated) {
    return;
  }

  constexpr int kHalfSize = 5;
  const Item* melee = EquippedMeleeWeapon();
  std::cout << "Player melee charge: ";
  if (melee == nullptr) {
    std::cout << "none";
  } else {
    std::cout << PlayerMeleeCharge() << "/" << CurrentMeleeCooldownMax();
    if (IsPlayerMeleeReady()) {
      std::cout << " READY!";
    }
  }
  std::cout << "\n";
  if (enemy->kind == EnemyKind::kMech) {
    std::cout << "Enemy melee charge: " << EnemyMeleeCharge() << "/"
              << enemy->melee_cooldown_turns;
    if (IsEnemyMeleeReady()) {
      std::cout << " READY!";
    }
    std::cout << "\n";
  }
  std::cout << text_database_.Get("combat_map_label") << "\n";
  const int enemy_half_extent = std::max(0, enemy->size / 2);
  for (int y = kHalfSize; y >= -kHalfSize; --y) {
    for (int x = -kHalfSize; x <= kHalfSize; ++x) {
      char cell = '.';
      if (x == 0 && y == 0) {
        cell = 'P';
      }
      if (x >= enemy->battle_x - enemy_half_extent &&
          x <= enemy->battle_x + enemy_half_extent &&
          y >= enemy->battle_y - enemy_half_extent &&
          y <= enemy->battle_y + enemy_half_extent) {
        cell = (cell == 'P') ? 'X' : 'E';
      }
      std::cout << cell << ' ';
    }
    std::cout << "\n";
  }
}

std::string Game::CombatTurnName(const CombatTurn& turn) const {
  std::string name;
  switch (turn.action) {
    case CombatAction::kWait:
      name = "waits";
      break;
    case CombatAction::kForward:
      name = "moves forward";
      break;
    case CombatAction::kBack:
      name = "moves back";
      break;
    case CombatAction::kLeft:
      name = "moves left";
      break;
    case CombatAction::kRight:
      name = "moves right";
      break;
    case CombatAction::kHeal:
      name = "repairs";
      break;
  }
  if (turn.use_melee) {
    return turn.action == CombatAction::kWait ? "uses melee" : name + " with melee";
  }
  return name;
}

std::string Game::DirectionToEnemy() const {
  const Enemy* enemy = CurrentEnemy();
  if (enemy == nullptr) {
    return "none";
  }
  if (enemy->battle_x == 0 && enemy->battle_y == 0) {
    return "point-blank";
  }

  std::string vertical;
  std::string horizontal;
  if (enemy->battle_y > 0) {
    vertical = "front";
  } else if (enemy->battle_y < 0) {
    vertical = "back";
  }
  if (enemy->battle_x > 0) {
    horizontal = "right";
  } else if (enemy->battle_x < 0) {
    horizontal = "left";
  }

  if (!vertical.empty() && !horizontal.empty()) {
    return vertical + "-" + horizontal;
  }
  return !vertical.empty() ? vertical : horizontal;
}

int Game::DistanceToEnemy() const {
  const Enemy* enemy = CurrentEnemy();
  if (enemy == nullptr) {
    return 0;
  }
  return DistanceToEnemyAt(enemy->battle_x, enemy->battle_y, enemy->size);
}

int Game::DistanceToEnemyAt(int enemy_x, int enemy_y, int enemy_size) const {
  const int half_extent = std::max(0, enemy_size / 2);
  const int x_distance = std::max(0, std::abs(enemy_x) - half_extent);
  const int y_distance = std::max(0, std::abs(enemy_y) - half_extent);
  return x_distance + y_distance;
}

void Game::PrintEncounter() const {
  const Enemy* enemy = CurrentEnemy();
  if (enemy == nullptr) {
    return;
  }

  std::cout << text_database_.Get("enemy_here") << " " << enemy->name << ": "
            << enemy->description << " (HP " << enemy->hp << ")\n";
  std::cout << text_database_.Get("enemy_type_prefix") << " "
            << (enemy->kind == EnemyKind::kMech ? text_database_.Get("enemy_type_mech")
                                                : text_database_.Get("enemy_type_organic"))
            << "\n";
  std::cout << text_database_.Get("combat_range_now") << " " << DistanceToEnemy()
            << " (" << DirectionToEnemy() << ")\n";
  std::cout << text_database_.Get("status_enemy_hp") << " " << enemy->hp << "/"
            << enemy->max_hp << "\n";
  std::cout << text_database_.Get("status_enemy_range") << " "
            << enemy->ranged_effective_distance << "\n";
  if (enemy->kind == EnemyKind::kMech) {
    std::cout << text_database_.Get("status_enemy_melee_ready") << " "
              << (IsEnemyMeleeReady() ? text_database_.Get("ready_yes")
                                      : text_database_.Get("ready_no"))
              << "\n";
    std::cout << text_database_.Get("status_enemy_melee_cooldown") << " "
              << EnemyMeleeCooldownTurns() << " " << text_database_.Get("turns_suffix")
              << "\n";
  }
  if (enemy->scanned) {
    std::cout << text_database_.Get("scan_hint_ready") << "\n";
  } else {
    std::cout << text_database_.Get("scan_hint_prompt") << "\n";
  }
  PrintCombatDiagram();
}

bool Game::CurrentRoomHasLivingEnemy() const {
  const Enemy* enemy = CurrentEnemy();
  return enemy != nullptr && !enemy->defeated;
}

int Game::FindInventoryIndex(const std::string& item_name) const {
  for (std::size_t i = 0; i < player_.inventory.size(); ++i) {
    const Item* item = FindItemById(player_.inventory[i]);
    if (item != nullptr && Normalize(item->name) == item_name) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

int Game::FindRoomItemIndex(const std::string& item_name) const {
  const Room* room = CurrentRoom();
  for (std::size_t i = 0; i < room->items.size(); ++i) {
    const Item* item = FindItemById(room->items[i]);
    if (item != nullptr && Normalize(item->name) == item_name) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

int Game::CurrentMaxHp() const {
  int hp = player_.base_max_hp;
  const BodySlot slots[] = {BodySlot::kHead, BodySlot::kArm, BodySlot::kLegs,
                            BodySlot::kCore};
  for (BodySlot slot : slots) {
    const Item* part = AttachedBodyPart(slot);
    if (part != nullptr) {
      hp += part->hp_bonus;
    }
  }
  return hp;
}

int Game::CurrentRangedDamage() const {
  const Item* ranged = EquippedRangedWeapon();
  int damage = ranged == nullptr ? 0 : ranged->ranged_damage;
  const BodySlot slots[] = {BodySlot::kHead, BodySlot::kArm, BodySlot::kLegs,
                            BodySlot::kCore};
  for (BodySlot slot : slots) {
    const Item* part = AttachedBodyPart(slot);
    if (part != nullptr) {
      damage += part->ranged_damage;
    }
  }
  return damage;
}

int Game::CurrentRangedEffectiveDistance() const {
  const Item* ranged = EquippedRangedWeapon();
  int distance = ranged == nullptr ? 0 : ranged->ranged_effective_distance;
  const BodySlot slots[] = {BodySlot::kHead, BodySlot::kArm, BodySlot::kLegs,
                            BodySlot::kCore};
  for (BodySlot slot : slots) {
    const Item* part = AttachedBodyPart(slot);
    if (part != nullptr && part->ranged_effective_distance > 0) {
      distance = std::max(distance, part->ranged_effective_distance);
    }
  }
  return distance;
}

int Game::CurrentMeleeDamage() const {
  const Item* melee = EquippedMeleeWeapon();
  int damage = melee == nullptr ? 0 : melee->melee_damage;
  const BodySlot slots[] = {BodySlot::kHead, BodySlot::kArm, BodySlot::kLegs,
                            BodySlot::kCore};
  for (BodySlot slot : slots) {
    const Item* part = AttachedBodyPart(slot);
    if (part != nullptr) {
      damage += part->melee_damage;
    }
  }
  return damage;
}

int Game::CurrentMeleeCooldownMax() const {
  const Item* melee = EquippedMeleeWeapon();
  return melee == nullptr ? 0 : melee->cooldown_turns;
}

const Item* Game::EquippedRangedWeapon() const {
  return player_.equipped_ranged_id.empty() ? nullptr
                                            : FindItemById(player_.equipped_ranged_id);
}

const Item* Game::EquippedMeleeWeapon() const {
  return player_.equipped_melee_id.empty() ? nullptr
                                           : FindItemById(player_.equipped_melee_id);
}

const Item* Game::AttachedBodyPart(BodySlot slot) const {
  const auto iterator = player_.body_parts.find(slot);
  if (iterator == player_.body_parts.end() || iterator->second.empty()) {
    return nullptr;
  }
  return FindItemById(iterator->second);
}

std::string Game::ItemDisplayName(const Item& item) const {
  if (item.kind == ItemKind::kRangedWeapon || item.kind == ItemKind::kMeleeWeapon) {
    return item.name + "[" + ItemStatsText(item) + "]";
  }
  return item.name + " (" + ItemStatsText(item) + ")";
}

std::string Game::EquippedItemName(const Item* item) const {
  return item == nullptr ? text_database_.Get("empty_slot") : ItemDisplayName(*item);
}

std::string Game::SlotName(BodySlot slot) const {
  switch (slot) {
    case BodySlot::kHead:
      return "head";
    case BodySlot::kArm:
      return "arm";
    case BodySlot::kLegs:
      return "legs";
    case BodySlot::kCore:
      return "core";
    case BodySlot::kNone:
      return "none";
  }
  return "none";
}

std::string Game::CompareRangedWeapon(const Item& candidate) const {
  std::ostringstream out;
  const Item* current = EquippedRangedWeapon();
  if (current == nullptr) {
    out << text_database_.Get("compare_empty_slot");
    return out.str();
  }
  out << text_database_.Get("compare_current_prefix") << " " << current->name
      << " | D" << SignedValue(candidate.ranged_damage - current->ranged_damage)
      << " R"
      << SignedValue(candidate.ranged_effective_distance -
                     current->ranged_effective_distance);
  return out.str();
}

std::string Game::CompareMeleeWeapon(const Item& candidate) const {
  std::ostringstream out;
  const Item* current = EquippedMeleeWeapon();
  if (current == nullptr) {
    out << text_database_.Get("compare_empty_slot");
    return out.str();
  }
  out << text_database_.Get("compare_current_prefix") << " " << current->name
      << " | D" << SignedValue(candidate.melee_damage - current->melee_damage)
      << " C" << SignedValue(current->cooldown_turns - candidate.cooldown_turns);
  return out.str();
}

std::string Game::CompareBodyPart(const Item& candidate) const {
  std::ostringstream out;
  const Item* current = AttachedBodyPart(candidate.body_slot);
  out << text_database_.Get("compare_slot_prefix") << " " << SlotName(candidate.body_slot)
      << ": ";
  if (current == nullptr) {
    out << text_database_.Get("compare_empty_slot");
    return out.str();
  }
  out << current->name << " | HP" << SignedValue(candidate.hp_bonus - current->hp_bonus)
      << " D" << SignedValue(candidate.ranged_damage - current->ranged_damage)
      << " M" << SignedValue(candidate.melee_damage - current->melee_damage);
  return out.str();
}

std::string Game::ItemStatsText(const Item& item) const {
  std::ostringstream stream;
  switch (item.kind) {
    case ItemKind::kConsumable:
      stream << "heal " << item.heal;
      break;
    case ItemKind::kRangedWeapon:
      stream << "D" << item.ranged_damage << "_R" << item.ranged_effective_distance;
      break;
    case ItemKind::kMeleeWeapon:
      stream << "D" << item.melee_damage << "_R1_C" << item.cooldown_turns;
      break;
    case ItemKind::kBodyPart:
      stream << SlotName(item.body_slot) << ", HP" << SignedValue(item.hp_bonus);
      if (item.ranged_damage > 0) {
        stream << ", D" << item.ranged_damage << "_R"
               << item.ranged_effective_distance;
      }
      if (item.melee_damage > 0) {
        stream << ", D" << item.melee_damage << "_R1";
      }
      break;
    case ItemKind::kQuest:
      stream << "quest";
      break;
  }
  return stream.str();
}

std::string Game::Normalize(const std::string& text) const {
  std::string result;
  result.reserve(text.size());
  for (char character : text) {
    if (character == '_' || character == '-') {
      result.push_back(' ');
      continue;
    }
    result.push_back(
        static_cast<char>(std::tolower(static_cast<unsigned char>(character))));
  }
  while (!result.empty() && result.front() == ' ') {
    result.erase(result.begin());
  }
  while (!result.empty() && result.back() == ' ') {
    result.pop_back();
  }
  return result;
}

std::vector<std::string> Game::SplitWords(const std::string& text) const {
  std::istringstream stream(text);
  std::vector<std::string> words;
  std::string word;
  while (stream >> word) {
    words.push_back(word);
  }
  return words;
}

Room* Game::CurrentRoom() {
  for (Room& room : world_.rooms) {
    if (room.id == current_room_id_) {
      return &room;
    }
  }
  return nullptr;
}

const Room* Game::CurrentRoom() const {
  for (const Room& room : world_.rooms) {
    if (room.id == current_room_id_) {
      return &room;
    }
  }
  return nullptr;
}

Enemy* Game::CurrentEnemy() {
  Room* room = CurrentRoom();
  if (room == nullptr || room->enemy_id.empty()) {
    return nullptr;
  }
  for (Enemy& enemy : world_.enemies) {
    if (enemy.id == room->enemy_id) {
      return &enemy;
    }
  }
  return nullptr;
}

const Enemy* Game::CurrentEnemy() const {
  const Room* room = CurrentRoom();
  if (room == nullptr || room->enemy_id.empty()) {
    return nullptr;
  }
  for (const Enemy& enemy : world_.enemies) {
    if (enemy.id == room->enemy_id) {
      return &enemy;
    }
  }
  return nullptr;
}

const Item* Game::FindItemById(const std::string& item_id) const {
  for (const Item& item : world_.items) {
    if (item.id == item_id) {
      return &item;
    }
  }
  return nullptr;
}

}  // namespace mech
