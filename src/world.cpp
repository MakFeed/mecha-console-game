#include "world.h"

#include <stdexcept>

#include "json_parser.h"

namespace mech {

namespace {

const JsonValue& RequireField(const JsonValue::Object& object,
                              const std::string& key) {
  const auto iterator = object.find(key);
  if (iterator == object.end()) {
    throw std::runtime_error("Missing world field: " + key);
  }
  return iterator->second;
}

ItemKind ParseItemKind(const std::string& value) {
  if (value == "consumable") {
    return ItemKind::kConsumable;
  }
  if (value == "ranged_weapon") {
    return ItemKind::kRangedWeapon;
  }
  if (value == "melee_weapon") {
    return ItemKind::kMeleeWeapon;
  }
  if (value == "body_part") {
    return ItemKind::kBodyPart;
  }
  if (value == "quest") {
    return ItemKind::kQuest;
  }
  throw std::runtime_error("Unknown item kind: " + value);
}

BodySlot ParseBodySlot(const std::string& value) {
  if (value == "none") {
    return BodySlot::kNone;
  }
  if (value == "head") {
    return BodySlot::kHead;
  }
  if (value == "arm") {
    return BodySlot::kArm;
  }
  if (value == "legs") {
    return BodySlot::kLegs;
  }
  if (value == "core") {
    return BodySlot::kCore;
  }
  throw std::runtime_error("Unknown body slot: " + value);
}

EnemyKind ParseEnemyKind(const std::string& value) {
  if (value == "organic") {
    return EnemyKind::kOrganic;
  }
  if (value == "mech") {
    return EnemyKind::kMech;
  }
  throw std::runtime_error("Unknown enemy kind: " + value);
}

}  // namespace

World LoadWorldFromFile(const std::string& path) {
  const JsonValue root = ParseJsonFile(path);
  const JsonValue::Object& object = root.AsObject();

  World world;

  const JsonValue::Object& player_object = RequireField(object, "player").AsObject();
  world.player.start_room_id = RequireField(player_object, "start_room").AsString();
  world.player.max_hp = RequireField(player_object, "max_hp").AsInt();

  const JsonValue::Object& goal_object = RequireField(object, "goal").AsObject();
  world.goal.room_id = RequireField(goal_object, "room_id").AsString();
  world.goal.item_id = RequireField(goal_object, "item_id").AsString();
  world.goal.enemy_id = RequireField(goal_object, "enemy_id").AsString();

  for (const JsonValue& item_value : RequireField(object, "items").AsArray()) {
    const JsonValue::Object& item_object = item_value.AsObject();
    Item item;
    item.id = RequireField(item_object, "id").AsString();
    item.name = RequireField(item_object, "name").AsString();
    item.description = RequireField(item_object, "description").AsString();
    item.kind = ParseItemKind(RequireField(item_object, "kind").AsString());
    item.body_slot = ParseBodySlot(RequireField(item_object, "body_slot").AsString());
    item.heal = RequireField(item_object, "heal").AsInt();
    item.hp_bonus = RequireField(item_object, "hp_bonus").AsInt();
    item.ranged_damage = RequireField(item_object, "ranged_damage").AsInt();
    item.ranged_effective_distance =
        RequireField(item_object, "ranged_effective_distance").AsInt();
    item.melee_damage = RequireField(item_object, "melee_damage").AsInt();
    item.cooldown_turns = RequireField(item_object, "cooldown_turns").AsInt();
    world.items.push_back(item);
  }

  for (const JsonValue& enemy_value : RequireField(object, "enemies").AsArray()) {
    const JsonValue::Object& enemy_object = enemy_value.AsObject();
    Enemy enemy;
    enemy.id = RequireField(enemy_object, "id").AsString();
    enemy.name = RequireField(enemy_object, "name").AsString();
    enemy.description = RequireField(enemy_object, "description").AsString();
    enemy.kind = ParseEnemyKind(RequireField(enemy_object, "kind").AsString());
    const auto size_iterator = enemy_object.find("size");
    if (size_iterator != enemy_object.end() && size_iterator->second.IsNumber()) {
      enemy.size = size_iterator->second.AsInt();
    }
    enemy.hp = RequireField(enemy_object, "hp").AsInt();
    enemy.max_hp = enemy.hp;
    enemy.ranged_damage = RequireField(enemy_object, "ranged_damage").AsInt();
    enemy.ranged_effective_distance =
        RequireField(enemy_object, "ranged_effective_distance").AsInt();
    enemy.melee_damage = RequireField(enemy_object, "melee_damage").AsInt();
    enemy.melee_cooldown_turns =
        RequireField(enemy_object, "melee_cooldown_turns").AsInt();
    enemy.repair_amount = RequireField(enemy_object, "repair_amount").AsInt();
    enemy.repair_charges = RequireField(enemy_object, "repair_charges").AsInt();
    enemy.current_repair_charges = enemy.repair_charges;
    enemy.start_distance = RequireField(enemy_object, "start_distance").AsInt();
    enemy.defeat_text = RequireField(enemy_object, "defeat_text").AsString();
    for (const JsonValue& drop_value : RequireField(enemy_object, "drops").AsArray()) {
      enemy.drops.push_back(drop_value.AsString());
    }
    world.enemies.push_back(enemy);
  }

  for (const JsonValue& room_value : RequireField(object, "rooms").AsArray()) {
    const JsonValue::Object& room_object = room_value.AsObject();
    Room room;
    room.id = RequireField(room_object, "id").AsString();
    room.name = RequireField(room_object, "name").AsString();
    room.description = RequireField(room_object, "description").AsString();

    const JsonValue::Object& exits_object = RequireField(room_object, "exits").AsObject();
    for (const auto& [direction, destination] : exits_object) {
      room.exits[direction] = destination.AsString();
    }

    for (const JsonValue& item_value : RequireField(room_object, "items").AsArray()) {
      room.items.push_back(item_value.AsString());
    }

    const auto enemy_iterator = room_object.find("enemy_id");
    if (enemy_iterator != room_object.end() && enemy_iterator->second.IsString()) {
      room.enemy_id = enemy_iterator->second.AsString();
    }

    world.rooms.push_back(room);
  }

  return world;
}

}  // namespace mech
