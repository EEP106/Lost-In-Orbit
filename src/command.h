#pragma once
#include "entity.h"
#include <cstdint>

enum class CMD_TYPE : uint8_t{
  NONE = 0,
  MOVE = 1,
  ROTATE = 2,
  MODIFY_BEHAVIOUR = 3,
  ADD = 4,
  REMOVE = 5,
  SWAP_ACTIVE = 6,
  SET_ACTION = 7,
  TILE_CHANGE = 8,
  SWAP_ENTITIES = 9,
  RESET_LEVEL = 10,
};

struct Command {
  CMD_TYPE type = CMD_TYPE::NONE;
  uint32_t timestamp;
};

struct SwapActiveEntityCommand : Command {
  int index_current;
  int index_previous;
  int* value_to_change;

  SwapActiveEntityCommand(int* activeEntityIndex, int limit){
    index_previous = *activeEntityIndex;
    index_current = *activeEntityIndex + 1;
    value_to_change = activeEntityIndex;
    index_current %= limit;
    type = CMD_TYPE::SWAP_ACTIVE;
  }
};

struct RemoveCommand : Command{
  int xPos;
  int yPos;
  Behaviour storedBehaviour;
  ENTITY_ID storedID;

  RemoveCommand(Entity* entity){
    xPos = entity->x;
    yPos = entity->y;
    storedBehaviour = entity->behaviour;
    storedID = entity->id;
    type = CMD_TYPE::REMOVE;
  }

  RemoveCommand(int xPos, int yPos, Behaviour behaviour, ENTITY_ID id){
    this->xPos = xPos;
    this->yPos = yPos;
    storedBehaviour = behaviour;
    storedID = id;
    type = CMD_TYPE::REMOVE;
  }
};

struct AddCommand : Command{
  int xPos;
  int yPos;
  ENTITY_ID id;

  AddCommand(int x, int y, ENTITY_ID id){
    this->xPos = x;
    this->yPos = y;
    this->id = id;
    type = CMD_TYPE::ADD;
  }
};

struct ModifyBehaviourCommand : Command {
  enum Mode{
    ADD,
    REMOVE
  };
  
  int xPos;
  int yPos;
  Behaviour flag;
  Mode mode;
  ModifyBehaviourCommand(Entity* entity, Behaviour flag, Mode mode){
  this->xPos = entity->x;
  this->yPos = entity->y;
  this->flag = flag;
  this->mode = mode;
  type = CMD_TYPE::MODIFY_BEHAVIOUR;
  }
};

struct RotateCommand : Command{
  int xPos;
  int yPos;
  Direction from;
  Direction to;

  RotateCommand(Entity* entity, Direction from, Direction to){
    this->xPos = entity->x;
    this->yPos = entity->y;
    this->from = from;
    this->to = to;
    type = CMD_TYPE::ROTATE;
  }
};

struct MoveCommand : Command {
  int xPos;
  int yPos;
  int xDir;
  int yDir;

  MoveCommand(Entity* entity, int xDir, int yDir){
    this->xPos = entity->x;
    this->yPos = entity->y;
    this->xDir = xDir;
    this->yDir = yDir;
    type = CMD_TYPE::MOVE;
  }

  MoveCommand(int xPos, int yPos, int xDir, int yDir){
    this->xPos = xPos;
    this->yPos = yPos;
    this->xDir = xDir;
    this->yDir = yDir;
    type = CMD_TYPE::MOVE;
  }
};

struct SetActionCommand : Command {
  int xPos;
  int yPos;
  Actions from;
  Actions to;

  SetActionCommand(Entity* entity, Actions action){
    this->xPos = entity->x;
    this->yPos = entity->y;
    this->from = entity->action;
    this->to = action;
    type = CMD_TYPE::SET_ACTION;
  }

  SetActionCommand(int xPos, int yPos, Actions from, Actions to){
    this->xPos = xPos;
    this->yPos = yPos;
    this->from= from;
    this->to = to;
    type = CMD_TYPE::SET_ACTION;
  }
};

struct TileChangeCommand : Command {
  int x;
  int y;

  uint16_t tileOld;
  uint16_t tileNew;

  TileChangeCommand(int x, int y, uint16_t tileOld, uint16_t tileNew) {
    this->x = x;
    this->y = y;

    this->tileOld = tileOld;
    this->tileNew = tileNew;
    type = CMD_TYPE::TILE_CHANGE;
  }
};

struct SwapEntitiesCommand : Command {
  int ax;
  int ay;
  int bx;
  int by;

  SwapEntitiesCommand(Entity* a, Entity* b){
    ax = a->x;
    ay = a->y;
    bx = b->x;
    by = b->y;
    type = CMD_TYPE::SWAP_ENTITIES;
  }
};

struct ResetLevelCommand : Command {
  int stepCount;   // how many commands sit before this one in the buffer

  ResetLevelCommand(int stepCount){
    this->stepCount = stepCount;
    type = CMD_TYPE::RESET_LEVEL;
  }
};

union AnyCommand {
  Command command;
  MoveCommand move;
  RotateCommand rotate;
  ModifyBehaviourCommand modify;
  AddCommand add;
  RemoveCommand remove;
  SwapActiveEntityCommand swap_active;
  SetActionCommand set_action;
  TileChangeCommand tile_change;
  SwapEntitiesCommand swap_entities;
  ResetLevelCommand reset_level;

  AnyCommand(MoveCommand mov){
    move = mov;
  };
  AnyCommand(RotateCommand rot){
    rotate = rot;
  };
  AnyCommand(ModifyBehaviourCommand mod){
    modify = mod;
  }
  AnyCommand(AddCommand add){
    this->add = add;
  }
  AnyCommand(RemoveCommand rem){
    remove = rem;
  }
  AnyCommand(SwapActiveEntityCommand swa){
    swap_active = swa;
  }
  AnyCommand(SetActionCommand sa){
    set_action = sa;
  }
  AnyCommand(TileChangeCommand tc) {
    tile_change = tc;
  }
  AnyCommand(SwapEntitiesCommand se){
    swap_entities = se;
  }
  AnyCommand(ResetLevelCommand rl){
    reset_level = rl;
  }
};

struct CommandBuffer{
  AnyCommand* allCommands;
  int capacity;
  int index;
  int queueHead;
  int head;
  uint32_t timestamp;
};

void ResetCommandBuffer(CommandBuffer* buffer);
void Push(CommandBuffer* cmdBuffer, AnyCommand cmd, LevelData* level);
void Queue(CommandBuffer* cmdBuffer, AnyCommand cmd);
void Flush(CommandBuffer* cmdBuffer, LevelData* level);
void CancleQueue(CommandBuffer* cmdBuffer, LevelData* level);
void Undo(CommandBuffer* cmdBuffer, LevelData* level);
void UndoTo(CommandBuffer* cmdBuffer, LevelData* level, int index);
void Redo(CommandBuffer* cmdBuffer, LevelData* level);
