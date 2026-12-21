#include "audioSystem.h"
#include "command.h"
#include "entity.h"
#include "levels.h"

void SFX_Walksound_check(Entity *mover, LevelData *level, int test_x, int test_y) {
  if (!HasBehaviour(mover, IS_PLAYER)) {
    return;
  }
  if (!IsWalkable(test_x, test_y, level)) {
    PlaySlimeWalkSFX(g_audioSystem, 0.9);
  } else {
    PlaySlimeWalkSFX(g_audioSystem, 1);
  }
}

bool TryMove(Entity* mover, LevelData* level,CommandBuffer* commandBuffer, int xDir, int yDir, int strength){
  if(HasBehaviour(mover, CAN_MOVE) == false){
    return false;
  }

  if(strength < 0){
    return false;
  }

  int test_x = mover->x + xDir;
  int test_y = mover->y + yDir;
  Entity* stepInto_entity = GetEntity(level, test_x, test_y);
  uint16_t stepInto_tile_id = GetCellID(level, test_x, test_y);
  if(stepInto_entity == nullptr){
    if(!IsSolid(test_x, test_y, level)){
      SFX_Walksound_check(mover,level,test_x, test_y);
      MoveCommand mv(mover, xDir, yDir);
      Queue(commandBuffer, mv);
      return true;
    }
    return false;
  }

  if(HasBehaviour(stepInto_entity, CAN_MOVE)){
    int targetX = stepInto_entity->x + xDir;
    int targetY = stepInto_entity->y + yDir;

    if(TryMove(stepInto_entity, level,commandBuffer, xDir, yDir, --strength)){
      SFX_Walksound_check(mover,level,test_x, test_y);
      if        (stepInto_entity->id == ENTITY_ID::LAVACREATURE && IsWalkable(targetX,targetY,level)) {
          PlaySFX(SFX_ID::PUSH      , 0.7f, randomLowPitch());
      } else if (stepInto_entity->id == ENTITY_ID::LAVACREATURE && !IsWalkable(targetX,targetY,level)) {
          PlaySFX(SFX_ID::HALF_PUSH , 0.7f, randomLowPitch());
      }
      MoveCommand mv(mover, xDir, yDir);
      AddBehaviour(mover, Behaviour::IS_PUSHING);
      Queue(commandBuffer, mv);
      return true;
    }
  }

  return false;
}
  
