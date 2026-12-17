#include "game_logic.h"
#include "arena.h"
#include "command.h"
#include "entity.h"
#include "gameState.h"
#include "levels.h"

struct SimulatedEntity{
  int x, y;
  ENTITY_ID id;
  bool isMoving = false;
  bool isBlocked = false;
  Behaviour behaviour;

  SimulatedEntity(Entity* entity){
    x = entity->x;
    y = entity->y;
    id = entity->id;
    behaviour = entity->behaviour;
  }
};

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

SimulatedEntity* GetEntity(SimulatedEntity* simulatedEntities, int simulatedEntitiesCount, int x, int y){
  for (int i = 0; i < simulatedEntitiesCount; i++){
    SimulatedEntity* entity = &simulatedEntities[i];
    if (entity->x != x || entity->y != y) continue;
    return entity;
  }

  return nullptr;  
}

void ProcessMovement(Memory::Arena* arena_scratch, ActionBuffer& actions, LevelData* level, SimulatedEntity* simulatedEntities, int simulatedEntitiesCount, int xDir, int yDir){
  // Push objects
  bool changed = true;
  while (changed){
    changed = false;
    for (int i = 0; i < level->entityCount; i++){
      SimulatedEntity* entity = &simulatedEntities[i];
      if (!entity->isMoving) continue;

      int xTarget = entity->x + xDir; 
      int yTarget = entity->y + yDir; 
      
      SimulatedEntity* intoEntity = GetEntity(simulatedEntities, simulatedEntitiesCount, xTarget, yTarget);
      if (intoEntity == nullptr) continue;
      if (intoEntity->isMoving) continue;

      intoEntity->isMoving = true;
      changed = true;
    }
  }
  
  // Check for solid in front of entity
  for (int i = 0; i < level->entityCount; i++){
    SimulatedEntity* entity = &simulatedEntities[i];
    int xTarget = entity->x + xDir; 
    int yTarget = entity->y + yDir; 

    if (IsSolid(xTarget, yTarget, level)){
      entity->isBlocked = true;
      entity->isMoving = false;
    }
  }

  // Propegate blocked through stacks of entities
  changed = true;
  while (changed){
    changed = false;
    for (int i = 0; i < level->entityCount; i++){
      SimulatedEntity* entity = &simulatedEntities[i];
      if (entity->isBlocked) continue;

      int xTarget = entity->x + xDir; 
      int yTarget = entity->y + yDir; 

      SimulatedEntity* intoEntity = GetEntity(simulatedEntities, simulatedEntitiesCount, xTarget, yTarget);
      if (intoEntity == nullptr) continue;
      if (!intoEntity->isBlocked) continue;

      entity->isBlocked = true;
      entity->isMoving = false;
      changed = true;
    }
  }

  // Sort the entities by the direction they should be moving in so commands work properly. 
  SimulatedEntity** sortedEntities = ALLOC_ARRAY(arena_scratch, SimulatedEntity*, simulatedEntitiesCount);
  for (int i = 0; i < simulatedEntitiesCount; i++) sortedEntities[i] = &simulatedEntities[i];

  auto sortEntititesByDirection = [xDir, yDir] (SimulatedEntity* a, SimulatedEntity* b) {
    return (a->x * xDir + a->y * yDir) > (b->x * xDir + b->y * yDir);
  };
  std::sort(sortedEntities, sortedEntities + simulatedEntitiesCount, sortEntititesByDirection);
  
  // Move entities
  for (int i = 0; i < level->entityCount; i++){
    SimulatedEntity& entity = *(sortedEntities[i]);
    if (!entity.isMoving) continue;
    MoveCommand move(entity.x, entity.y, xDir, yDir);
    actions.Append(move);
    entity.x += xDir;
    entity.y += yDir;
  }

  // TODO: Moving and sticky spread their movement to other sticky.

  // TODO: Moving and canSlide keep moving after movements and cause another step in ProccesMovement(). 

  // TODO: Entites over space should fall,
  // Behaviour::STICKY makes an entity supported as long as a connected entity with Behaviour::STICKY is on ground. 
}

void TakeInput(Memory::Arena* arena_scratch, Gameplay* game, int xDir, int yDir){
  LevelData* level = GetCurrentLevel(game);
  CommandBuffer* commandBuffer = game->commandBuffer;
  Entity* playerEntity = GetActiveEntity(game);

  const Behaviour PLAYER_BEHAVIOURS = (Behaviour)(RESPOND_TO_INPUT | CAN_MOVE);
  if (playerEntity == nullptr || !HasBehaviour(playerEntity, PLAYER_BEHAVIOURS)){
    return;
  }

  ActionBuffer actions(arena_scratch);

  int simulatedEntitiesCount = 0;
  SimulatedEntity* player;
  SimulatedEntity* simulatedEntities = ALLOC_ARRAY(arena_scratch, SimulatedEntity, level->entityCount);
  for (int i = 0; i < level->entityCount; i++) {
    Entity* entity = &level->entityBuffer[i];
    if (!entity->active) continue;
    simulatedEntities[i] = SimulatedEntity(entity);
    simulatedEntitiesCount++;

    if (entity == playerEntity){
      player = &simulatedEntities[i];      
    }
  }
  assert(player != nullptr);

  // Rotate the player
  Direction moveDirection = DirectionFromXY(xDir, yDir);
  if (playerEntity->facing_current != moveDirection){
    RotateCommand rotate(playerEntity, playerEntity->facing_current, moveDirection);
    actions.Append(rotate);
    actions.steps++;
  }

  // Player starts as the source of movement and everything else conditionally follows along in ProcessMovement
  player->isMoving = true;
  ProcessMovement(arena_scratch, actions, level, simulatedEntities, simulatedEntitiesCount, xDir, yDir);

  // HACK: this is only to allow me to test the logic.
  // TODO: The ActionsBuffer needs to be passed to the main game so it can can now what happened during the tick.
  // TODO: Rework animations so they work off of the ActionsBuffer.
  for (int i = 0; i < actions.index; i++){
    Queue(commandBuffer, actions.commands[i]);
  }

  if (actions.index > 0){
    Flush(commandBuffer, level);
  }
}
