#include "levelRenderer.h"
#include "arena.h"
#include "entity.h"
#include "gameState.h"
#include "levels.h"
#include "rendering.h"
#include "spriteLibrary.h"
#include "common.h"
#include "rippleShaders.h"
#include <algorithm>
#include <cmath>

static constexpr int SLIME_RIPPLE_SLOT = 3;

static SPRITE_ID GoalSpriteFromTileID(int tile_id){
  switch(tile_id){
    case 1:  return SPRITE_ID::Goal_Portal;
    case 2:  return SPRITE_ID::Goal_Portal_Flipped;
    case 0:
    default: return SPRITE_ID::Goal;
  }
}

void RenderLevel(GameData* gameData, SDL_Renderer* renderer){
  Gameplay* gameplay = &gameData->scenes.gameplay;
  LevelData* level = &gameplay->levels[gameplay->currentLevelIndex];
  
  Sprite* sprite;
  switch(level->tileset->type){
    case TILESETS::Dungeon:
    sprite = GetSprite(SPRITE_ID::dungeon_tileset, gameData->spriteBuffer);
    break;
    case TILESETS::NONE:
    case TILESETS::COUNT:
    assert(false);
    break;
  }
  
  for(int x = 0; x < level->w; x++){
    for (int y = 0 ; y < level->h; y++) {
      uint16_t id = GetCellID(level, x, y);
      RenderTile(sprite, id, level, renderer, &gameData->camera, x, y, 1, 1);
    }
  }
  
  if(level->objects_cells != nullptr){
    for(int x = 0; x < level->w; x++){
      for(int y = 0; y < level->h; y++){
        uint16_t id = level->objects_cells[y * level->w + x];
        if(id == 0) continue;
        RenderTile(sprite, id - 1, level, renderer, &gameData->camera, x, y, 1, 1);
      }
    }
  }
    if(level->overlay_cells != nullptr){
    for(int x = 0; x < level->w; x++){
      for(int y = 0; y < level->h; y++){
        uint16_t id = level->overlay_cells[y * level->w + x];
        if(id == 0) continue;
        RenderTile(sprite, id - 1, level, renderer, &gameData->camera, x, y, 1, 1);
      }
    }
  }
      if(level->overlay_cells_2 != nullptr){
    for(int x = 0; x < level->w; x++){
      for(int y = 0; y < level->h; y++){
        uint16_t id = level->overlay_cells_2[y * level->w + x];
        if(id == 0) continue;
        RenderTile(sprite, id - 1, level, renderer, &gameData->camera, x, y, 1, 1);
      }
    }
  }
      if(level->overlay_cells_3 != nullptr){
    for(int x = 0; x < level->w; x++){
      for(int y = 0; y < level->h; y++){
        uint16_t id = level->overlay_cells_3[y * level->w + x];
        if(id == 0) continue;
        RenderTile(sprite, id - 1, level, renderer, &gameData->camera, x, y, 1, 1);
      }
    }
  }
  
for(int i = 0; i < level->goalCount; i++){
  Goal goal = level->goals[i];
  Sprite* goal_sprite = GetSprite(GoalSpriteFromTileID(goal.tile_id), gameData->spriteBuffer);
  int count = GetSpriteCount(goal_sprite);
  int frame = 0;
  if(count > 1 && goal_sprite->framerate > 0){
    frame = (int)((*gameData->ticks_total * goal_sprite->framerate) / FPS % count);
  }
  RenderSprite_OnTile({frame, goal_sprite}, level, renderer, &gameData->camera, goal.x, goal.y);
}
}

bool IsEntityBelowOtherEntity(Entity* a, Entity* b){
  return a->y < b->y;
}

static void BeginSlimeRipple(GameData* data, SDL_Renderer* renderer){
  float t = (float)(*data->ticks_total) / FPS;
  SHADERS::BeginRipple(renderer, SLIME_RIPPLE_SLOT, {t, 0.015f, 1.0f, 3.0f, 0.0f});
}

void RenderEntityFalling(GameData* data, SDL_Renderer* renderer, Entity* entity){
  LevelData* level = GetCurrentLevel(&data->scenes.gameplay);
  SpriteRenderInfo sprite = GetSprite_FromEntityState(entity, data->spriteBuffer, data->ticks_total);
  float scale = std::lerp(1.0, 0.8, entity->progress_01);
  float alpha = std::lerp(1.0, 0.0, entity->progress_01);
  RenderSprite_OnTile(sprite, level, renderer, &data->camera, entity->x, entity->y, scale, alpha);

  if(entity == GetActiveEntity(&data->scenes.gameplay)){
    SpriteRenderInfo slime = GetSprite(SPRITE_ID::Slime, data->spriteBuffer);  
    RenderSprite_OnTile(slime, level, renderer, &data->camera, entity->x, entity->y, scale, alpha);
  }
}

void RenderEntities(GameData* data, SDL_Renderer* renderer){
  LevelData* lvl = &data->scenes.gameplay.levels[data->scenes.gameplay.currentLevelIndex];
  
  Entity** SortedEntities = ALLOC_ARRAY(data->arena_scratch, Entity*, lvl->entityCount);
  for (int i = 0; i < lvl->entityCount; i++) {
    SortedEntities[i] = &lvl->entityBuffer[i];
  }
  
  std::sort(SortedEntities, SortedEntities + lvl->entityCount, IsEntityBelowOtherEntity);
  
  Gameplay* gameplay = &data->scenes.gameplay;
  Entity* activeEntity = gameplay->activePlayerBuffer[gameplay->activePlayerIndex];
  
  for (int i = 0; i < lvl->entityCount; i++) {
    Entity* entity = SortedEntities[i];
    if(entity->active == false){
      continue;
    }

    if (entity->action == Actions::FALLING){
      RenderEntityFalling(data, renderer, entity);
      continue;
    }
    
    bool floating = !IsWalkable(entity->x, entity->y, lvl);
    if(entity->action == Actions::MOVING){
      floating = floating || !IsWalkable(entity->x_prev, entity->y_prev, lvl); // also float when moving from a non walkable tile to a walkable tile
    }
    SpriteRenderInfo sprite = GetSprite_FromEntityState(entity, data->spriteBuffer, data->ticks_total, floating);
    float x_animated = std::lerp(entity->x_prev, entity->x, entity->progress_01);
    float y_animated = std::lerp(entity->y_prev, entity->y, entity->progress_01);
    float ground_y = y_animated;
    float shake_x = 0;
    if(entity->shake_duration > 0){
      shake_x = sinf(entity->shake_duration * 80.0f) * SHAKE_STRENGTH;
    }
    if(entity->action == Actions::MOVING && HasBehaviour(entity, Behaviour::JUMPS)){
      y_animated -= (data->scenes.gameplay.commandBuffer->timestamp % 2 == 0 ? 0.2 : 0.1) * sinf(entity->progress_01 * 3.14);
    }
    
    Sprite* dropshadow = &data->spriteBuffer[(int)SPRITE_ID::Dropshadow];
    
    bool is_slime = entity->id == ENTITY_ID::SLIME;
    if(is_slime) BeginSlimeRipple(data, renderer);
    RenderSprite_OnTile(sprite, lvl, renderer, &data->camera, x_animated + shake_x, y_animated, 1, 1, false);
    if(is_slime) SHADERS::EndRipple(renderer);

    if(entity->id == ENTITY_ID::PLAYER){
      SpriteRenderInfo selection_marker = GetSprite(SPRITE_ID::Slime, data->spriteBuffer);
      BeginSlimeRipple(data, renderer);
      RenderSprite_OnTile(selection_marker, lvl, renderer, &data->camera, x_animated, ground_y);
      SHADERS::EndRipple(renderer);
    }
  }        
}
