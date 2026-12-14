#pragma once
#include <cassert>
#include <cstdint>

struct LevelData;
struct CommandBuffer;
struct Gameplay;

enum Behaviour : uint32_t {
  NONE = 0,
  CAN_MOVE = 1 << 0,
  IS_PLAYER = 1 << 1,
  RESPOND_TO_INPUT = 1 << 2,
  CAN_ROTATE = 1 << 3,
  // 1 << 4 not taken
  IS_PUSHING = 1 << 5,
  ONTO_LAVA = 1 << 6,
  SUPPORTABLE = 1 << 7,
};

enum class Actions {
  NONE = 0,
  MOVING = 1,
  // 2 not taken
  FALLING = 3,
};

enum class Direction {
  RIGHT,
  LEFT,
  UP,
  DOWN
};

inline Direction DirectionFromXY(int xDir, int yDir){
  assert(xDir * yDir == 0);
  if(xDir ==  1) { return Direction::RIGHT; }
  if(xDir == -1) { return Direction::LEFT;  }
  if(yDir ==  1) { return Direction::UP;    }
  else           { return Direction::DOWN;  }
}

inline void XYFromDirection(Direction dir, int& xDir, int& yDir){
  switch (dir) {

    case Direction::RIGHT:
      xDir = 1;
      yDir = 0;
      break;
    case Direction::LEFT:
      xDir = -1;
      yDir = 0;
      break;
    case Direction::UP:
      xDir = 0;
      yDir = 1;
      break;
    case Direction::DOWN:
      xDir = 0;
      yDir = -1;
      break;
  }
}

enum class ENTITY_ID : uint8_t {
  PLAYER = 0,
  LAVACREATURE = 2,
  TEST_ENTITY = 3,
  SLIME = 4,
};

struct Position{
  int x;
  int y;
};

struct Entity{
  Actions action;
  ENTITY_ID id;
  bool active;
  Direction facing_current;
  Direction facing_previous;
  int strength;
  int x;
  int y;
  int x_prev;
  int y_prev;
  float progress_01;
  float shake_duration;
  float shake_cooldown;
  Behaviour behaviour;
  int slime_anim_state;      // 0 = idle, 1 = playing, 2 = finished
  int slime_anim_dir;  // 1 right, 2 left, 3 up, 4 down
  uint64_t slime_anim_start;
  uint64_t slime_last_move;
};

Entity* GetActiveEntity(Gameplay* gameplay);
bool IsMoving(Entity* entity);
bool HasBehaviour(Entity* entity, Behaviour flags);
void InitializeBaseBehaviour(Entity* entity);
void SetBehaviour(Entity* entity, Behaviour flags);
void AddBehaviour(Entity* entity, Behaviour flags);
void RemoveBehaviour(Entity* entity, Behaviour flags);
void PostMove(Entity* entity, LevelData* level, CommandBuffer* commandBuffer);
void PostRotation(Entity* entity, LevelData* level, CommandBuffer* commandBuffer, Direction from, Direction to);
void PreRotation(Entity* entity, LevelData* level,CommandBuffer* commandBuffer, Direction from, Direction to);
bool IsActing(Entity* e);
// void SnapEntityToEndOfAction(Entity* entity);
