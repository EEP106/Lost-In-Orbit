#include <cstdint>
#include <fstream>
#include <vector>
#include "levels.h"
#include "arena.h"
#include "audioSystem.h"
#include "command.h"
#include "Parsers/json.hpp"
#include "common.h"
#include "entity.h"
#include "tilesetLibrary.h"
using namespace std;
using namespace nlohmann;

void CreateLevel(Arena* arena, LevelData* level, Tileset* tileset, const char* level_name){
  level->goalCount = 0;
  fstream stream(level_name);
  auto result = json::parse(stream);
  
  bool found = false;
  vector<uint16_t> levelData = AssetManagement::GetCellDataFromJsonLayer(result, "ground", &found); 
  
  assert(found);
  int first_non_zero_id = AssetManagement::GetFirstNonZeroCell(&levelData);
  int id_offset = Get_Tileset_ID_Offset_From_Tilemap(first_non_zero_id, result);
  level->w = result["width"].get<int>();
  level->h = result["height"].get<int>();
  level->level_path = level_name;
  level->tileset = tileset;
  int cell_count = level->w * level->h;
  if(level->cell_capacity < cell_count){
    level->original_cells = ALLOC_ARRAY(arena, uint16_t, cell_count);
    level->cells = ALLOC_ARRAY(arena, uint16_t, cell_count);
    level->objects_cells = ALLOC_ARRAY(arena, uint16_t, cell_count);
    level->cell_capacity = cell_count;
  }
  for (int i = 0; i < level->w * level->h; i++) {
    int local_id = levelData[i] - id_offset;
    if(local_id < 0){
      local_id = 0;
    }
    level->cells[i] = local_id;
    level->original_cells[i] = level->cells[i];
  }
  
  vector<uint16_t> onLevel = AssetManagement::GetCellDataFromJsonLayer(result, "on_level", &found);
  if(found){
    int firstNonZero = AssetManagement::GetFirstNonZeroCell(&onLevel);
    id_offset = Get_Tileset_ID_Offset_From_Tilemap(firstNonZero, result);
    level->goalCount = 0;
    
    for (int i = 0; i < level->w * level->h; i++) {
      int local_id = onLevel[i] - id_offset + 1;
      if(local_id > 0){
        level->goalCount++;
      }
      
      for (int i = 0; i < cell_count; i++) {
        level->objects_cells[i] = 0;
      }
      vector<uint16_t> objects = AssetManagement::GetCellDataFromJsonLayer(result, "objects", &found);
      if(found){
        for (int i = 0; i < cell_count; i++) {
          level->objects_cells[i] = objects[i] == 0 ? 0 : GetLocalTileID(objects[i], result) + 1;
        }
      }
    }
    level->overlay_cells = nullptr;
    vector<uint16_t> overlay = AssetManagement::GetCellDataFromJsonLayer(result, "ground_overlay", &found);
    if(found){
      level->overlay_cells = ALLOC_ARRAY(arena, uint16_t, level->w * level->h);
      for (int i = 0; i < level->w * level->h; i++) {
        level->overlay_cells[i] = overlay[i] == 0 ? 0 : GetLocalTileID(overlay[i], result) + 1;
      }
    }
    
    if(level->goal_capacity < level->goalCount){
      level->goals = ALLOC_ARRAY(arena, Goal, level->goalCount);
      level->goal_capacity = level->goalCount;
    }
    int index = 0;
    for (int i = 0; i < level->w * level->h; i++) {
      int local_id = onLevel[i] - id_offset + 1;
      if(local_id < 0){
        local_id = 0;
      }
      if(local_id != 0){
        int x;
        int y;
        Convert1DTo2D(i, level->w, &x, &y);
        level->goals[index].x = x; 
        level->goals[index].y = y; 
        index++;
      }
    }  
  }
}

void resetCells(LevelData* level) {
  int cellCount = level->w * level->h;
  for (int i = 0; i < cellCount; i++) {
    level->cells[i] = level->original_cells[i];
  }
}

void CreateEntities(LevelData* lvl_data, Arena* arena){
  Reset(arena);
  lvl_data->entityCount = 0;
  lvl_data->entityBuffer = (Entity*)Memory::Allocate(arena, sizeof(Entity) * 256);
  
  fstream stream(lvl_data->level_path);
  auto result = json::parse(stream);
  
  bool found = false;
  vector<uint16_t> entities = AssetManagement::GetCellDataFromJsonLayer(result, "entities", &found);
  
  if(!found){
    return;
  }
  
  for (int i = 0; i < lvl_data->w * lvl_data->h; i++) {
    if(entities[i] == 0){
      continue;
    }
    uint16_t entity_id = GetLocalTileID(entities[i], result);
    int x;
    int y;
    Convert1DTo2D(i, lvl_data->w, &x, &y);
    AddEntity((ENTITY_ID)entity_id, x, y, lvl_data);
  }    
}

Entity* GetNextAvailableEntity(LevelData* level) {
  for (int i = 0; i < level->entityCount; i++) {
    if(level->entityBuffer[i].active == false){
      return &level->entityBuffer[i];
    }
  }
  
  return &level->entityBuffer[level->entityCount++];
}

void AddEntity(ENTITY_ID entity_id, int x, int y, LevelData *level){
  Entity* entity = GetEntity(level, x, y);
  
  if(entity == nullptr){
    entity = GetNextAvailableEntity(level);
  }
  
  entity->active = true;
  entity->x = x;
  entity->y = y;
  entity->x_prev = x;
  entity->y_prev = y;
  entity->id = entity_id;
  entity->action = Actions::NONE;
  InitializeBaseBehaviour(entity);
}

void RemoveEntity(int x, int y, LevelData* level){
  Entity* entity = GetEntity(level, x, y);
  if(entity == nullptr){
    return;
  }
  *entity = {};
}


bool IsWalkable(int x, int y, LevelData* level){
  if(x < 0 || y < 0 || x >= level->w || y >= level->h) return false;
  int i = y * level->w + x;
  
  if(!level->tileset->walkableBuffer[level->cells[i]]) return false;
  
  if(level->objects_cells != nullptr && level->objects_cells[i] != 0){
    if(!level->tileset->walkableBuffer[level->objects_cells[i] - 1]) return false;   // stored as id + 1
  }
  return true;
}

bool IsSolid(int x, int y, LevelData* level){
  if(x < 0 || y < 0 || x >= level->w || y >= level->h) return true;
  int i = y * level->w + x;
  
  if(level->tileset->solidBuffer[level->cells[i]]) return true;

  if(level->objects_cells != nullptr && level->objects_cells[i] != 0){
    if(level->tileset->solidBuffer[level->objects_cells[i] - 1]) return true;   // stored as id + 1
  }
  return false;
}

bool IsToxic(int x, int y, LevelData* level) {
  if(x < 0 || y < 0 || x >= level->w || y >= level->h) return false;
  int i = y * level->w + x;

  if (level->tileset->toxicBuffer[level->cells[i]]) return true;

  if (level->overlay_cells != nullptr && level->overlay_cells[i] != 0) {
    if (level->tileset->toxicBuffer[level->overlay_cells[i] - 1]) return true;
  }
  return false;
}

void MushroomOverToxic(LevelData* level, CommandBuffer* command_buffer) {

  for (int i = 0; i < level->entityCount; i++) {
    Entity* entity = &level->entityBuffer[i];

    if (!entity->active || entity->id != ENTITY_ID::MUSHROOM) {
      continue;
    }

    if (IsToxic(entity->x, entity->y, level)) {

      uint16_t oldTile = GetCellID(level, entity->x, entity->y);
      TileChangeCommand tile(entity->x, entity->y, oldTile, 3); // The new tile that it should be changed to

      printf("Mushroom Over Toxic\n");
      RemoveCommand remove(entity);
      command_buffer->timestamp--;
      Queue(command_buffer, tile);
      Queue(command_buffer, remove);
      PlaySFX(SFX_ID::MUSHROOM_ACID);
      command_buffer->timestamp++;
    }
  }
}

uint16_t GetCellID(LevelData* level, int x, int y){
  return level->cells[y * level->w + x];
}

Entity* GetEntity(LevelData* level, int x, int y, int* entityIndex){
  return GetEntity(level->entityBuffer, level->entityCount, x, y, entityIndex);
}

Entity* GetEntity(Entity* entities, int length, int x, int y, int* entityIndex){
  for (int i = 0; i < length; i++) {
    if(entities[i].x == x && entities[i].y == y){
      if (entityIndex != nullptr) *entityIndex = i;
      return &entities[i];
    }
  }
  
  return nullptr; 
}

Entity* RaycastFirstEntity(int x_origin, int y_origin, Direction direction, LevelData* level, bool ignore_walls){
  Position facingVector;
  switch (direction) {
    case Direction::RIGHT:
    facingVector = {1, 0};
    break;
    case Direction::LEFT:
    facingVector = {-1, 0};
    break;
    case Direction::UP:
    facingVector = {0, 1};
    break;
    case Direction::DOWN:
    facingVector = {0, -1};
    break;
  }
  
  int x_search = x_origin + facingVector.x;
  int y_search = y_origin + facingVector.y;
  
  while(x_search > 0 && x_search < level->w && y_search > 0 && y_search < level->h){
    if(!ignore_walls && !IsSolid(x_search, y_search, level)){
      break;
    }
    
    Entity* entity_search = GetEntity(level, x_search, y_search);
    if(entity_search != nullptr){
      return entity_search;
    }
    
    x_search += facingVector.x;
    y_search += facingVector.y;
  }
  
  return nullptr;
}

namespace AssetManagement{
  std::vector<uint16_t> GetCellDataFromJsonLayer(nlohmann::json& parsedJson, const char* layerName, bool* wasFound){
    std::vector<uint16_t> result;
    *wasFound = false;
    for (const auto& layer : parsedJson["layers"]) {
      if (layer["name"] == layerName) {
        result = layer["data"].get<vector<uint16_t>>();
        *wasFound = true;
        break;
      }
    }   
    return result;
  }
  
  int GetFirstNonZeroCell(std::vector<uint16_t> *list){
    for (int id : *list) {
      if(id != 0){
        return id;
      }
    } 
    assert(false);
    return -1;
  }
}
