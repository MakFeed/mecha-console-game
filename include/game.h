#ifndef MECH_DUEL_INCLUDE_GAME_H_
#define MECH_DUEL_INCLUDE_GAME_H_

#include <string>
#include <unordered_map>
#include <vector>

#include "text_database.h"
#include "world.h"

namespace mech {

struct PlayerState {
  int hp = 0;
  int base_max_hp = 0;
  int melee_cooldown = 0;
  std::vector<std::string> inventory;
  std::string equipped_ranged_id;
  std::string equipped_melee_id;
  std::unordered_map<BodySlot, std::string> body_parts;
};

class Game {
 public:
  Game(TextDatabase text_database, World world);

  void Run();

 private:
  enum class CombatAction {
    kWait,
    kForward,
    kBack,
    kLeft,
    kRight,
    kHeal,
  };

  struct CombatTurn {
    CombatAction action = CombatAction::kWait;
    bool use_melee = false;
  };

  void PrintIntro() const;
  void PrintHud() const;
  void DescribeCurrentRoom() const;
  void PrintStatus() const;
  void PrintInventory() const;
  void PrintHelp() const;
  void ScanEnemy();
  void HandleCommand(const std::string& input);
  void MovePlayer(const std::string& direction);
  void TakeItem(const std::string& item_name);
  void EquipItem(const std::string& item_name);
  void UseItem(const std::string& item_name);
  void BeginCombatIfNeeded();
  void ResolveCombatTurn(const CombatTurn& player_turn);
  CombatTurn ParseCombatTurn(const std::string& input, bool* handled) const;
  CombatTurn ChooseEnemyCombatTurn() const;
  std::pair<int, int> MovementDeltaForPlayer(CombatAction action) const;
  std::pair<int, int> MovementDeltaForEnemy(CombatAction action) const;
  int ComputeRangedDamage(int base_damage, int effective_distance,
                          int actual_distance) const;
  int FindHealingItemIndex() const;
  bool IsMovementAction(CombatAction action) const;
  bool IsPlayerMeleeReady() const;
  bool IsEnemyMeleeReady() const;
  int PlayerMeleeCooldownTurns() const;
  int EnemyMeleeCooldownTurns() const;
  int PlayerMeleeCharge() const;
  int EnemyMeleeCharge() const;
  void AdvanceCombatCooldowns(Enemy* enemy);
  int DistanceAfterTurn(CombatAction player_action, CombatAction enemy_action) const;
  int ScoreEnemyTurn(const CombatTurn& turn) const;
  int DistanceToEnemyAt(int enemy_x, int enemy_y, int enemy_size) const;
  void PrintCombatDiagram() const;
  std::string CombatTurnName(const CombatTurn& turn) const;
  std::string DirectionToEnemy() const;
  int DistanceToEnemy() const;
  void PrintEncounter() const;
  bool CurrentRoomHasLivingEnemy() const;
  int FindInventoryIndex(const std::string& item_name) const;
  int FindRoomItemIndex(const std::string& item_name) const;
  int CurrentMaxHp() const;
  int CurrentRangedDamage() const;
  int CurrentRangedEffectiveDistance() const;
  int CurrentMeleeDamage() const;
  int CurrentMeleeCooldownMax() const;
  const Item* EquippedRangedWeapon() const;
  const Item* EquippedMeleeWeapon() const;
  const Item* AttachedBodyPart(BodySlot slot) const;
  std::string ItemDisplayName(const Item& item) const;
  std::string EquippedItemName(const Item* item) const;
  std::string SlotName(BodySlot slot) const;
  std::string CompareRangedWeapon(const Item& candidate) const;
  std::string CompareMeleeWeapon(const Item& candidate) const;
  std::string CompareBodyPart(const Item& candidate) const;
  std::string ItemStatsText(const Item& item) const;
  std::string Normalize(const std::string& text) const;
  std::vector<std::string> SplitWords(const std::string& text) const;
  Room* CurrentRoom();
  const Room* CurrentRoom() const;
  Enemy* CurrentEnemy();
  const Enemy* CurrentEnemy() const;
  const Item* FindItemById(const std::string& item_id) const;

  TextDatabase text_database_;
  World world_;
  PlayerState player_;
  std::string current_room_id_;
  bool won_ = false;
  bool quit_ = false;
};

}  // namespace mech

#endif  // MECH_DUEL_INCLUDE_GAME_H_
