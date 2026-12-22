#include "game_logic.h"
#include <algorithm>
#include <cassert>
#include "arena.h"
#include "command.h"
#include "entity.h"
#include "levels.h"

const Behaviour PLAYER_BEHAVIOURS = (Behaviour)(IS_PLAYER);

struct SimulatedEntity{
  int x, y;
  ENTITY_ID id;
  bool isMoving = false;
  Behaviour behaviour;

  SimulatedEntity(Entity* entity){
    x = entity->x;
    y = entity->y;
    id = entity->id;
    behaviour = entity->behaviour;
  }
};

struct SimLevelData{
  int width, height;
  bool* walkableBuffer;
  bool* slipperyBuffer;
  bool* solidBuffer;
  bool* lavaBuffer;
  int* tileIDBuffer;

  SimLevelData(LevelData* level, Memory::Arena* arena_scratch){
    width = level->w;
    height = level->h;
    int size = width * height;
    walkableBuffer = ALLOC_ARRAY(arena_scratch, bool, size)
    slipperyBuffer = ALLOC_ARRAY(arena_scratch, bool, size)
    solidBuffer = ALLOC_ARRAY(arena_scratch, bool, size)
    lavaBuffer = ALLOC_ARRAY(arena_scratch, bool, size)
    tileIDBuffer = ALLOC_ARRAY(arena_scratch, int, size);

    for (int i = 0; i < size; i++){  
      int x = i % width;
      int y = i / width;
      walkableBuffer[i] = IsWalkable(x, y, level);
      slipperyBuffer[i] = IsSlippery(x, y, level);
      solidBuffer[i] = IsSolid(x, y, level);
      lavaBuffer[i] = IsLava(x, y, level);
      tileIDBuffer[i] = level->cells[i];
    }
  }
};

template<typename ShouldRemove>
void RemoveEntities(SimulatedEntity* simulatedEntities, int& simulatedEntitiesCount, ShouldRemove shouldRemove){
  int writeIndex = 0;
  for (int i = 0; i < simulatedEntitiesCount; i++){
    if (shouldRemove(i)) continue;

    simulatedEntities[writeIndex] = simulatedEntities[i];
    writeIndex++;
  }
  simulatedEntitiesCount = writeIndex;
}

SimulatedEntity* GetEntity(SimulatedEntity* simulatedEntities, int simulatedEntitiesCount, int x, int y, int* entityIndex = nullptr){
  for (int i = 0; i < simulatedEntitiesCount; i++){
    SimulatedEntity* entity = &simulatedEntities[i];
    if (entity->x != x || entity->y != y) continue;
    if (entityIndex != nullptr) *entityIndex = i;
    return entity;
  }

  return nullptr;  
}

bool IsWithinLevelBounds(int x, int y, SimLevelData& level){
  return x > 0 && x < level.width && y > 0 && y < level.height;
}

bool GetTilePropertyAtPosition(int x, int y, bool* tilePropertyBuffer, int levelWidth){
  int position = x + y * levelWidth;
  return tilePropertyBuffer[position];
}
int GetTilePropertyAtPosition(int x, int y, int* tilePropertyBuffer, int levelWidth){
  int position = x + y * levelWidth;
  return tilePropertyBuffer[position];
}

bool IsWalkable(int x, int y, SimLevelData& level){
  if (!IsWithinLevelBounds(x, y, level)) return false;
  return GetTilePropertyAtPosition(x, y, level.walkableBuffer, level.width);
}
bool IsSolid(int x, int y, SimLevelData& level){
  if (!IsWithinLevelBounds(x, y, level)) return false;
  return GetTilePropertyAtPosition(x, y, level.solidBuffer, level.width);
}
bool IsSlippery(int x, int y, SimLevelData& level){
  if (!IsWithinLevelBounds(x, y, level)) return true;
  return GetTilePropertyAtPosition(x, y, level.slipperyBuffer, level.width);
}
bool IsLava(int x, int y, SimLevelData& level){
  if (!IsWithinLevelBounds(x, y, level)) return false;
  return GetTilePropertyAtPosition(x, y, level.lavaBuffer, level.width);
}
int GetTileID(int x, int y, SimLevelData& level){
  assert(IsWithinLevelBounds(x, y, level));
  return GetTilePropertyAtPosition(x, y, level.tileIDBuffer, level.width);
}

void SetTileID(int id, int x, int y, SimLevelData& level){
  int position = x + y * level.width;
  level.tileIDBuffer[position] = id;
}

// TODO: Undoing resets crashes the game
// TODO: Game crashes when moving without a player present.
// TODO: Dont let the player move into lava

void ProcessMovement(Memory::Arena* arena_scratch, ActionBuffer& actions, SimLevelData& level, SimulatedEntity* simulatedEntities, int simulatedEntitiesCount, int xDir, int yDir, int queuedRemoveEntityCount = 0){
  bool* isBlocked = ALLOC_ARRAY(arena_scratch, bool, simulatedEntitiesCount);
  
  // Check for solid in front of entity
  for (int i = 0; i < simulatedEntitiesCount; i++){
    SimulatedEntity* entity = &simulatedEntities[i];
    int xTarget = entity->x + xDir; 
    int yTarget = entity->y + yDir; 

    if (IsSolid(xTarget, yTarget, level)){
      isBlocked[i] = true;
    }
  }

  // Propegate blocked through stacks of entities
  bool changed = true;
  while (changed){
    changed = false;
    for (int i = 0; i < simulatedEntitiesCount; i++){
      SimulatedEntity* entity = &simulatedEntities[i];
      if (isBlocked[i]) continue;

      int xTarget = entity->x + xDir; 
      int yTarget = entity->y + yDir; 

      int intoEntityIndex;
      SimulatedEntity* intoEntity = GetEntity(simulatedEntities, simulatedEntitiesCount, xTarget, yTarget, &intoEntityIndex);
      if (intoEntity == nullptr) continue;
      if (!isBlocked[intoEntityIndex]) continue;

      isBlocked[i] = true;
      changed = true;
    }
  }

  // Shuffle player and infront if the player could not move on the first turn.
  if (actions.steps == 0){
    int playerIndex = 0;
    SimulatedEntity* player;
    for (int i = 0; i < simulatedEntitiesCount; i++){
      if ((simulatedEntities[i].behaviour & PLAYER_BEHAVIOURS) != PLAYER_BEHAVIOURS) continue;
      player = &simulatedEntities[i];
      playerIndex = i;
      break;
    }
    assert(player != nullptr); // Dont know howd you get here but defensive programming ig.

    SimulatedEntity* intoEntity = GetEntity(simulatedEntities, simulatedEntitiesCount, player->x + xDir, player->y + yDir);
    bool canShuffle = intoEntity != nullptr && intoEntity->id == ENTITY_ID::SLIME;
    canShuffle &= player->isMoving;
    canShuffle &= isBlocked[playerIndex]; 

    if (canShuffle){
      SwapEntitiesCommand shuffle(player->x, player->y, intoEntity->x, intoEntity->y);
      actions.Append(shuffle);
      return; // Since we dont want to do anything else after shuffling.
    }
  }

  // Both pushing objects and STICKY pulling each other need to be in one operation because otherwise they may only partially push eachother.
  changed = true;
  while (changed){
    changed = false;
    for (int i = 0; i < simulatedEntitiesCount; i++){
      SimulatedEntity* entity = &simulatedEntities[i];
      if (!entity->isMoving) continue;
      if (isBlocked[i]) continue;

      for (int d = 0; d < 4; d++){
        int xPos, yPos;
        XYFromDirection((Direction)d, xPos, yPos);
        // Since x/yPos have not been offset by the entity position yet they work as directions so we can compare like this.
        bool isPushing = (xDir == xPos && yDir == yPos);
        xPos += entity->x;
        yPos += entity->y;

        if (!(entity->behaviour & STICKY) && !isPushing) continue;
        
        int intoEntityIndex;
        SimulatedEntity* intoEntity = GetEntity(simulatedEntities, simulatedEntitiesCount, xPos, yPos, &intoEntityIndex);
        if (intoEntity == nullptr) continue;
        if (isBlocked[intoEntityIndex]) continue;
        if (intoEntity->isMoving) continue;
        if (!(intoEntity->behaviour & STICKY) && !isPushing) continue;

        intoEntity->isMoving = true;
        changed = true;
      }
    }
  }

  for (int i = 0; i < simulatedEntitiesCount; i++){
    SimulatedEntity* entity = &simulatedEntities[i];
    if (isBlocked[i]) entity->isMoving = false;
  }

  // Sort the entities by the direction they should be moving in so commands work properly. 
  SimulatedEntity** sortedEntities = ALLOC_ARRAY(arena_scratch, SimulatedEntity*, simulatedEntitiesCount);
  for (int i = 0; i < simulatedEntitiesCount; i++) sortedEntities[i] = &simulatedEntities[i];

  auto sortEntititesByDirection = [xDir, yDir] (SimulatedEntity* a, SimulatedEntity* b) {
    return (a->x * xDir + a->y * yDir) > (b->x * xDir + b->y * yDir);
  };
  std::sort(sortedEntities, sortedEntities + simulatedEntitiesCount, sortEntititesByDirection);
  
  // Move entities
  for (int i = 0; i < simulatedEntitiesCount; i++){
    SimulatedEntity& entity = *(sortedEntities[i]);
    if (!entity.isMoving) continue;
    MoveCommand move(entity.x, entity.y, xDir, yDir);
    actions.Append(move);
    entity.x += xDir;
    entity.y += yDir;
  }

  bool* isOverLava = ALLOC_ARRAY(arena_scratch, bool, simulatedEntitiesCount);

  //  Entities over lava melt.
  bool again = false;
  for (int i = 0; i < simulatedEntitiesCount; i++){
    SimulatedEntity& entity = simulatedEntities[i];
    if (!IsLava(entity.x, entity.y, level)) continue;
    isOverLava[i] = true;

    // HACK: setting from NONE because we dont expect to be moving when undoing.
    SetActionCommand melt(entity.x, entity.y, Actions::NONE, Actions::MELTING); 
    actions.Append(melt, 1);

    if (entity.id == ENTITY_ID::LAVACREATURE){
      int tileOld = GetTileID(entity.x, entity.y, level);
      const int tileNew = 31;
      TileChangeCommand fillTile(entity.x, entity.y, tileOld, tileNew);
      actions.Append(fillTile, 2);
      SetTileID(tileNew, entity.x, entity.y, level);

      int position = entity.x + entity.y * level.width;
      level.walkableBuffer[position] = true;
      level.slipperyBuffer[position] = false;
      level.solidBuffer[position] = false;
      level.lavaBuffer[position] = false;
    }
  }
  RemoveEntities(simulatedEntities, simulatedEntitiesCount, [&isOverLava] (int i) {return isOverLava[i];});

  bool* isSupported = ALLOC_ARRAY(arena_scratch, bool, simulatedEntitiesCount);

  // Seed isSupported
  for (int i = 0; i < simulatedEntitiesCount; i++){
    SimulatedEntity& entity = simulatedEntities[i];
    isSupported[i] = IsWalkable(entity.x, entity.y, level);
  }
  
  // Flood fill isSupported
  changed = true;
  while (changed){
    changed = false;
    for (int i = 0; i < simulatedEntitiesCount; i++){
      if (!isSupported[i]) continue;
      SimulatedEntity& entity = simulatedEntities[i];
      if (!(entity.behaviour & STICKY)) continue; 

      for (int d = 0; d < 4; d++){
        int xPos, yPos;
        XYFromDirection((Direction)d, xPos, yPos);
        xPos += entity.x;
        yPos += entity.y;
        
        int intoEntityIndex;
        SimulatedEntity* intoEntity = GetEntity(simulatedEntities, simulatedEntitiesCount, xPos, yPos, &intoEntityIndex);
        if (intoEntity == nullptr) continue;
        if (isSupported[intoEntityIndex]) continue;
        if (!(intoEntity->behaviour & STICKY)) continue;

        isSupported[intoEntityIndex] = true;
        changed = true;
      }
    }
  }
  
  // Make entities fall if not over ground
 for (int i = 0; i < simulatedEntitiesCount; i++){
    if (isSupported[i]) continue;
    SimulatedEntity& entity = simulatedEntities[i];

    // HACK: setting from NONE because we dont expect to be moving when undoing.
    SetActionCommand fall(entity.x, entity.y, Actions::NONE, Actions::FALLING);
    actions.Append(fall, 1);
    again = true;
  }
  RemoveEntities(simulatedEntities, simulatedEntitiesCount, [&isSupported] (int i) {return !isSupported[i];});

  bool* hasGrip = ALLOC_ARRAY(arena_scratch, bool, simulatedEntitiesCount);

  // Seed hasGrip
  for (int i = 0; i < simulatedEntitiesCount; i++){
    SimulatedEntity& entity = simulatedEntities[i];
    hasGrip[i] = !IsSlippery(entity.x, entity.y, level);
  }

  // Flood fill hasGrip
  changed = true;
  while (changed) {
    changed = false;
    for (int i = 0; i < simulatedEntitiesCount; i++){
      if (!hasGrip[i]) continue;
      SimulatedEntity& entity = simulatedEntities[i];

      for (int d = 0; d < 4; d++){
        int xPos, yPos;
        XYFromDirection((Direction)d, xPos, yPos);
        // Since x/yPos have not been offset by the entity position yet they work as directions so we can compare like this.
        bool isBlocking = (xDir == -xPos && yDir == -yPos);
        xPos += entity.x;
        yPos += entity.y;

        if (!(entity.behaviour & STICKY) && !isBlocking) continue;
        
        int intoEntityIndex;
        SimulatedEntity* intoEntity = GetEntity(simulatedEntities, simulatedEntitiesCount, xPos, yPos, &intoEntityIndex);
        if (intoEntity == nullptr) continue;
        if (hasGrip[intoEntityIndex]) continue;
        if (!(intoEntity->behaviour & STICKY) && !isBlocking) continue;

        hasGrip[intoEntityIndex] = true;
        changed = true;
      }
    }
  }

  // Stop entities that have grip.
  for (int i = 0; i < simulatedEntitiesCount; i++){
    if (!hasGrip[i]) continue;
    SimulatedEntity& entity = simulatedEntities[i];
    entity.isMoving = false;
  }

  // Check if moving entitites are on slippery and call again if so.
  for (int i = 0; i < simulatedEntitiesCount; i++){
    SimulatedEntity& entity = simulatedEntities[i];
    if (!entity.isMoving) continue;
    if (hasGrip[i]) continue;

    again = true;
  }

  if (again){
    actions.steps++;

    ProcessMovement(arena_scratch, actions, level, simulatedEntities, simulatedEntitiesCount, xDir, yDir, queuedRemoveEntityCount);
  }
}

// TODO: Play sounds appropriate for the movement at each step.
// The player moving is SFX::SLIME_WALK. Look at soundSystem.cpp:PlaySlimeWalkSFX
// - play at 0.9 volume when player over space.
// Play SFX::PUSH when a lavacreature is pushed and SFX::HALF_PUSH if it is pushed into space.
// - 0.7 volume, randomLowPitch()

ActionBuffer TakeInput(Memory::Arena* arena_scratch, LevelData* level, CommandBuffer* commandBuffer, Entity* playerEntity, int xDir, int yDir){
  ActionBuffer actions(arena_scratch);
  SimLevelData simLevel(level, arena_scratch);

  if (playerEntity == nullptr || !HasBehaviour(playerEntity, PLAYER_BEHAVIOURS)){
    return actions;
  }

  int simulatedEntitiesCount = 0;
  SimulatedEntity* player;
  SimulatedEntity* simulatedEntities = ALLOC_ARRAY(arena_scratch, SimulatedEntity, level->entityCount);
  for (int i = 0; i < level->entityCount; i++) {
    Entity* entity = &level->entityBuffer[i];
    if (!entity->active) continue;
    simulatedEntities[simulatedEntitiesCount] = SimulatedEntity(entity);

    if (entity == playerEntity){
      player = &simulatedEntities[simulatedEntitiesCount];      
    }
    simulatedEntitiesCount++;
  }
  if (player == nullptr) return actions;

  // Rotate the player
  Direction moveDirection = DirectionFromXY(xDir, yDir);
  if (playerEntity->facing_current != moveDirection){
    RotateCommand rotate(playerEntity, playerEntity->facing_current, moveDirection);
    actions.Append(rotate);
  }

  // Player starts as the source of movement and everything else conditionally follows along in ProcessMovement
  player->isMoving = true;
  ProcessMovement(arena_scratch, actions, simLevel, simulatedEntities, simulatedEntitiesCount, xDir, yDir);
  actions.Sort();

  return actions;
}
