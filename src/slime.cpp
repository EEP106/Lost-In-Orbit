#include "arena.h"
#include "entity.h"
#include "levels.h"
#include "command.h"

enum class SlimeMovable {Undetermined, Movable, Blocked, Pushed};

Entity* GetSlime(Entity** slimeBuffer, int slimeCount, int x, int y, int* slimeIndex = nullptr){
  for (int i = 0; i < slimeCount; i++){
    Entity* slime = slimeBuffer[i];
    if (slime->x != x) continue;
    if (slime->y != y) continue;

    if (slimeIndex != nullptr) *slimeIndex = i;
    return slime;
  }

  return nullptr;
}

void GetConnectedSlimesTo(Entity* entity, LevelData* level, Memory::Arena* arena_scratch, Entity*** slimesConnected, int& connectedCount){
  bool* slimeIndexConnected = ALLOC_ARRAY(arena_scratch, bool, level->entityCount);
  
  for (int d = 0; d < 4; d++){
    Direction dir = (Direction)d;
    int xPos, yPos;
    XYFromDirection(dir, xPos, yPos);
    xPos += entity->x;
    yPos += entity->y;

    int intoEntityIndex;
    Entity* intoEntity = GetEntity(level, xPos, yPos, &intoEntityIndex);
    if (intoEntity == nullptr) continue;
    if (!intoEntity->active) continue;
    if (intoEntity->id != ENTITY_ID::SLIME) continue;

    slimeIndexConnected[intoEntityIndex] = true;
  }

  bool changed = true;
  while (changed){
    changed = false;
    for (int i = 0; i < level->entityCount; i++){
      if (!slimeIndexConnected[i]) continue;
  
      Entity* slime = &level->entityBuffer[i];
      if (!slime->active) continue;
      if (slime->id != ENTITY_ID::SLIME) continue;

      for (int d = 0; d < 4; d++){
        Direction dir = (Direction)d;
        int xPos, yPos;
        XYFromDirection(dir, xPos, yPos);
        xPos += slime->x;
        yPos += slime->y;

        int intoEntityIndex;
        Entity* intoEntity = GetEntity(level, xPos, yPos, &intoEntityIndex);
        if (intoEntity == nullptr) continue;
        if (!intoEntity->active) continue;
        if (intoEntity->id != ENTITY_ID::SLIME) continue;

        if (slimeIndexConnected[intoEntityIndex]) continue;
        slimeIndexConnected[intoEntityIndex] = true;
        changed = true;
      }
    }
  }

  *slimesConnected = ALLOC_ARRAY(arena_scratch, Entity*, level->entityCount);
  connectedCount = 0;

  for (int i = 0; i < level->entityCount; i++){
    if (slimeIndexConnected[i]){
      (*slimesConnected)[connectedCount] = &level->entityBuffer[i];
      connectedCount++;
    } 
  }
}

bool EntityHasMoveQueued(CommandBuffer* command, Entity* entity){
  for(int i = command->index; i < command->queueHead; i++){
    AnyCommand cmd = command->allCommands[i];
    if (cmd.command.type != CMD_TYPE::MOVE) continue; 
    MoveCommand move = cmd.move;

    if (entity->x == move.xPos && entity->y == move.yPos) return true;
  }

  return false;
}

bool CheckShapeChanged(Entity** slimeBuffer, SlimeMovable* slimeMovableStates, int slimeCount){
  for (int i = 0; i < slimeCount; i++){
    if (slimeMovableStates[i] != SlimeMovable::Blocked) continue;
    Entity* blockedSlime = slimeBuffer[i];

    for (int j = 0; j < 4; j++){
      Direction dir = (Direction)j;
      int xPos, yPos;
      XYFromDirection(dir, xPos, yPos);
      xPos += blockedSlime->x;
      yPos += blockedSlime->y;

      int intoSlimeIndex;
      Entity* intoSlime = GetSlime(slimeBuffer, slimeCount, xPos, yPos, &intoSlimeIndex);
      if (intoSlime == nullptr) continue;
      if (!intoSlime->active) continue;

      switch (slimeMovableStates[intoSlimeIndex]) {
        case SlimeMovable::Undetermined:
        case SlimeMovable::Blocked:
          break;
        case SlimeMovable::Movable:
        case SlimeMovable::Pushed:
          return true;
      }
    }
  }
  return false;
}

void MoveSlime(Memory::Arena* arena_scratch, LevelData* level, CommandBuffer* command, int xDir, int yDir, bool* shapeChanged){
  int slimeCount = 0;
  for (int i = 0; i < level->entityCount; i++){
    Entity* entity = &level->entityBuffer[i];
    if (entity->active && entity->id == ENTITY_ID::SLIME){
      slimeCount++;
    }
  }
  if (slimeCount == 0) {    
    if (shapeChanged != nullptr) *shapeChanged = false;
    return;
  }
  
  Entity** slimeBuffer = ALLOC_ARRAY(arena_scratch, Entity*, slimeCount);
  int index = 0;
  for (int i = 0; i < level->entityCount; i++){
    Entity* entity = &level->entityBuffer[i];
    if (entity->active && entity->id == ENTITY_ID::SLIME){
      slimeBuffer[index] = entity;
      index++;
    }
  }

  SlimeMovable* slimeMovableStates = ALLOC_ARRAY(arena_scratch, SlimeMovable, slimeCount);
  for (int i = 0; i < slimeCount; i++) slimeMovableStates[i] = SlimeMovable::Undetermined;

  // Mark already moving slimes as moving, happens when player pushes slimes.
  for (int i = 0; i < slimeCount; i++){
    Entity* slime = slimeBuffer[i];
    if (EntityHasMoveQueued(command, slime)){
      slimeMovableStates[i] = SlimeMovable::Pushed;
    } 
  }

  // Conditionally mark slimes as blocked iterativley.
  for (int i = 0; i < slimeCount; i++){
    if (slimeMovableStates[i] == SlimeMovable::Pushed) continue;
    Entity* slime = slimeBuffer[i];
    int targetX = slime->x;
    int targetY = slime->y;
    Entity* targetEntity = slime;
    while (targetEntity != nullptr) {
      targetX += xDir;
      targetY += yDir;

      if (IsSolid(targetX, targetY, level)){
        slimeMovableStates[i] = SlimeMovable::Blocked;
        break;
      }

      targetEntity = GetEntity(level, targetX, targetY);
      if (targetEntity == nullptr) break;
      if (!targetEntity->active) break;
      if (targetEntity->id == ENTITY_ID::SLIME || targetEntity->id == ENTITY_ID::PLAYER) break;
    }
  }

  bool propagating = true;
  while (propagating){
    propagating = false;
    for (int i = 0; i < slimeCount; i++){
      if (slimeMovableStates[i] == SlimeMovable::Pushed || slimeMovableStates[i] == SlimeMovable::Blocked) continue;
      
      Entity* slime = slimeBuffer[i];
      int moveIntoEntityIndex = 0;
      Entity* moveIntoEntity = GetSlime(slimeBuffer, slimeCount, slime->x + xDir, slime->y + yDir, &moveIntoEntityIndex);

      if (moveIntoEntity == nullptr) continue;
      if (slimeMovableStates[moveIntoEntityIndex] == SlimeMovable::Blocked){
        slimeMovableStates[i] = SlimeMovable::Blocked;
        propagating = true;
      }
    }
  }

  // Seed movable from player
  for (int i = 0; i < level->entityCount; i++){
    Entity* player = &level->entityBuffer[i];
    if (!player->active) continue;
    if (player->id != ENTITY_ID::PLAYER) continue;

    for (int j = 0; j < 4; j++){
      Direction dir = (Direction)j;
      int xPos, yPos;
      XYFromDirection(dir, xPos, yPos);
      xPos += player->x;
      yPos += player->y;

      int intoEntityIndex;
      Entity* intoEntity = GetSlime(slimeBuffer, slimeCount, xPos, yPos, &intoEntityIndex);
      if (intoEntity == nullptr) continue;
      if (!intoEntity->active) continue;
      auto intoState = slimeMovableStates[intoEntityIndex];
      if (intoState != SlimeMovable::Undetermined) {
        if (shapeChanged != nullptr && intoState == SlimeMovable::Blocked) *shapeChanged = true;
        continue;
      }

      slimeMovableStates[intoEntityIndex] = SlimeMovable::Movable;
    }
  }

  // Propagate movable to adjacent and not blocked.
  propagating = true;
  while (propagating){
    propagating = false;
    for (int i = 0; i < slimeCount; i++){
      if (slimeMovableStates[i] != SlimeMovable::Undetermined) continue;
      Entity* slime = slimeBuffer[i];

      for (int j = 0; j < 4; j++){
        Direction dir = (Direction)j;
        int xPos, yPos;
        XYFromDirection(dir, xPos, yPos);
        xPos += slime->x;
        yPos += slime->y;

        int intoEntityIndex;
        Entity* intoEntity = GetSlime(slimeBuffer, slimeCount, xPos, yPos, &intoEntityIndex);
        if (intoEntity == nullptr) continue;
        if (!intoEntity->active) continue;

        switch (slimeMovableStates[intoEntityIndex]) {
          case SlimeMovable::Undetermined:
          case SlimeMovable::Blocked:
            break;
          case SlimeMovable::Movable:
          case SlimeMovable::Pushed:
            slimeMovableStates[i] = SlimeMovable::Movable;
            propagating = true;
            break;
        }
      }
    }
  }

  if (shapeChanged != nullptr){
    if (!*shapeChanged){
      *shapeChanged = CheckShapeChanged(slimeBuffer, slimeMovableStates, slimeCount);
    }
  }

  int slimeMovableCount = 0;
  Entity** slimeMovableBuffer = ALLOC_ARRAY(arena_scratch, Entity*, slimeCount);
  for(int i = 0; i < slimeCount; i++){
    if (slimeMovableStates[i] != SlimeMovable::Movable) continue;
    slimeMovableBuffer[slimeMovableCount] = slimeBuffer[i];
    slimeMovableCount++;
  }

  auto sortSlimeByDirection = [&] (Entity* a, Entity* b) {
    return (a->x * xDir + a->y * yDir) > (b->x * xDir + b->y * yDir);
  };
  std::sort(slimeMovableBuffer, slimeMovableBuffer + slimeMovableCount, sortSlimeByDirection);

  for (int i = 0; i < slimeMovableCount; i++){
    Entity* slime = slimeMovableBuffer[i];

    int steps = 0;
    int targetX = slime->x;
    int targetY = slime->y;
    Entity* targetEntity = slime;
    while (targetEntity != nullptr) {
      targetX += xDir;
      targetY += yDir;

      targetEntity = GetEntity(level, targetX, targetY);
      if (targetEntity == nullptr) break;
      if (!targetEntity->active) break;
      if (targetEntity->id == ENTITY_ID::SLIME || targetEntity->id == ENTITY_ID::PLAYER) break;
      steps++;
    }

    for (int i = steps; i > 0; i--){
      int x = slime->x + xDir * i;
      int y = slime->y + yDir * i;
      Entity* entity = GetEntity(level, x, y);

      MoveCommand moveInfront(entity, xDir, yDir);
      Queue(command, moveInfront);
    }

    MoveCommand move(slime, xDir, yDir);
    Queue(command, move);
  }
}

bool TryShuffle(LevelData* level, CommandBuffer* command, int xDir, int yDir){
  bool hasShuffled = false;
  for (int i = 0; i < level->entityCount; i++){
    Entity* player = &level->entityBuffer[i];
    if (!player->active) continue;
    if (player->id != ENTITY_ID::PLAYER) continue;

    Entity* inFront = GetEntity(level, player->x + xDir, player->y + yDir);
    if (inFront == nullptr) continue;
    if (!inFront->active) continue;
    if (inFront->id != ENTITY_ID::SLIME) continue;

    SwapEntitiesCommand swap(player, inFront);
    Queue(command, swap);
    hasShuffled = true;
  }

  return hasShuffled;
}

Entity** GetUnsupportedEntities(int& unsupportedCount, Memory::Arena* arena_scratch, LevelData* level){
  bool* supportedBuffer = ALLOC_ARRAY(arena_scratch, bool, level->entityCount);

  for (int i = 0; i < level->entityCount; i++){
    Entity* entity = &level->entityBuffer[i];
    bool isWalkable = IsWalkable(entity->x, entity->y, level);
    supportedBuffer[i] = isWalkable;
  }

  bool changed = true;
  while (changed){
    changed = false;
    for (int i = 0; i < level->entityCount; i++){
      if (supportedBuffer[i]) continue;
      
      Entity* entity = &level->entityBuffer[i];
      if (!entity->active) continue;
      if (!HasBehaviour(entity, SUPPORTABLE)) continue;
      
      for (int d = 0; d < 4; d++){
        Direction dir = (Direction)d;
        int xPos, yPos;
        XYFromDirection(dir, xPos, yPos);
        xPos += entity->x;
        yPos += entity->y;

        int connectedEntityIndex;
        Entity* connectedEntity = GetEntity(level, xPos, yPos, &connectedEntityIndex);
        if (connectedEntity == nullptr) continue;
        if (!HasBehaviour(connectedEntity, SUPPORTABLE)) continue;
        if (supportedBuffer[connectedEntityIndex]){
          supportedBuffer[i] = true;
          changed = true;
          break;
        }
      }
    }
  }

  unsupportedCount = 0;
  Entity** entitiesSupported = ALLOC_ARRAY(arena_scratch, Entity*, level->entityCount);

  for (int i = 0; i < level->entityCount; i++){
    if (!supportedBuffer[i]){
      entitiesSupported[unsupportedCount] = &level->entityBuffer[i];
      unsupportedCount++;
    }
  }

  return entitiesSupported;
}
