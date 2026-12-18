#include "game_logic.h"
#include <algorithm>
#include "arena.h"
#include "command.h"
#include "entity.h"
#include "levels.h"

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

void QueueRemoveSimulatedEntity(int indexToRemove, int& simulatedEntitiesCount, int& queuedRemoveEntityCount, SimulatedEntity* simulatedEntities ){
  assert(simulatedEntities != nullptr);
  simulatedEntitiesCount--;
  auto holder = simulatedEntities[indexToRemove];
  simulatedEntities[indexToRemove] = simulatedEntities[simulatedEntitiesCount];
  simulatedEntities[simulatedEntitiesCount] = holder;
  queuedRemoveEntityCount++;
}

bool CanMove(LevelData* level, Entity* entity, int xDir, int yDir, int& pushingCount){  
  pushingCount = 0;
  int xTarget = entity->x;
  int yTarget = entity->y;
  Entity* stepIntoEntity = entity;

  while (stepIntoEntity != nullptr){
    pushingCount++;
    xTarget += xDir;
    yTarget += yDir;

    if (IsSolid(xTarget, yTarget, level)){
      return false;
    }

    stepIntoEntity = GetEntity(level, xTarget, yTarget);
  }

  return true;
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

void ProcessMovement(Memory::Arena* arena_scratch, ActionBuffer& actions, LevelData* level, SimulatedEntity* simulatedEntities, int simulatedEntitiesCount, int xDir, int yDir, int queuedRemoveEntityCount = 0){
  // Look for entities that fell and remove them.  
  int lastStepLength;
  AnyCommand *lastStepCommands = actions.GetStep(actions.steps - 1, lastStepLength);

  for (int i = 0; i < lastStepLength; i++){
    AnyCommand command = lastStepCommands[i];
    if (command.command.type != CMD_TYPE::SET_ACTION) continue;
    SetActionCommand setAction = command.set_action;
    
    if (setAction.from != Actions::NONE) continue;
    if (setAction.to != Actions::FALLING && setAction.to != Actions::MELTING) continue;

    int entityIndex;
    SimulatedEntity* entity = GetEntity(simulatedEntities, simulatedEntitiesCount + queuedRemoveEntityCount, setAction.xPos, setAction.yPos, &entityIndex);
    assert(entity != nullptr);

    RemoveCommand remove(entity->x, entity->y, entity->behaviour, entity->id);
    actions.Append(remove);

    if (setAction.to == Actions::MELTING && entity->id == ENTITY_ID::LAVACREATURE){
      int oldCellID = GetCellID(level, entity->x, entity->y);
      int newCellID = 31;
      TileChangeCommand fill(entity->x, entity->y, oldCellID, newCellID);
      actions.Append(fill);      
    }
  }
  queuedRemoveEntityCount = 0;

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

  AnyCommand* nextTickActions = ALLOC_ARRAY(arena_scratch, AnyCommand, simulatedEntitiesCount)

  //  Entities over lava melt.
  bool again = false;
  for (int i = 0; i < simulatedEntitiesCount; i++){
    SimulatedEntity& entity = simulatedEntities[i];
    if (!IsLava(entity.x, entity.y, level)) continue;

    // HACK: setting from NONE because we dont expect to be moving when undoing.
    SetActionCommand melt(entity.x, entity.y, Actions::NONE, Actions::MELTING); 
    nextTickActions[i] = melt;
    again = true;
  }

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
    nextTickActions[i] = fall;
    again = true;
  }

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
        xPos += entity.x;
        yPos += entity.y;
        
        int intoEntityIndex;
        SimulatedEntity* intoEntity = GetEntity(simulatedEntities, simulatedEntitiesCount, xPos, yPos, &intoEntityIndex);
        if (intoEntity == nullptr) continue;
        if (hasGrip[intoEntityIndex]) continue;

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

  // TODO: Readd shuffle.

  if (again){
    actions.steps++;

    for (int i = 0; i < simulatedEntitiesCount; i++){
      nextTickActions
      // You should know what idiocy you where working on here.
    }
    
    ProcessMovement(arena_scratch, actions, level, simulatedEntities, simulatedEntitiesCount, xDir, yDir, queuedRemoveEntityCount);
  }
}

ActionBuffer TakeInput(Memory::Arena* arena_scratch, LevelData* level, CommandBuffer* commandBuffer, Entity* playerEntity, int xDir, int yDir){
  ActionBuffer actions(arena_scratch);

  const Behaviour PLAYER_BEHAVIOURS = (Behaviour)(RESPOND_TO_INPUT | CAN_MOVE);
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
  ProcessMovement(arena_scratch, actions, level, simulatedEntities, simulatedEntitiesCount, xDir, yDir);

  return actions;
}
