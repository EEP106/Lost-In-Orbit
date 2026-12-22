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

struct GoalTileDef{
  int id; // first tile id (the one you place in Tiled)
  int frames; // number of consecutive tiles in the animation
};

static const GoalTileDef GOAL_TILES[] = {
  {0, 1},
  {1, 4},
  {6, 4},
};

static bool IsGoalTile(int local_id){
  for(const GoalTileDef& g : GOAL_TILES){
    if(g.id == local_id) return true;
  }
  return false;
}

int GetGoalFrameCount(int tile_id){
  for(const GoalTileDef& g : GOAL_TILES){
    if(g.id == tile_id) return g.frames;
  }
  return 1;
}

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

  for (int i = 0; i < cell_count; i++) {
    level->objects_cells[i] = 0;
  }

  vector<uint16_t> objects = AssetManagement::GetCellDataFromJsonLayer(result, "objects", &found);
  if(found){
    for (int i = 0; i < cell_count; i++) {
      if(objects[i] != 0){
        level->objects_cells[i] = GetLocalTileID(objects[i], result) + 1;
      }
    }
  } 

level->goalCount = 0;
vector<uint16_t> goal_cells = AssetManagement::GetCellDataFromJsonLayer(result, "goals", &found);
if(found){
  int goal_count = 0;
  for (int i = 0; i < cell_count; i++) {
    if(goal_cells[i] != 0) goal_count++;
  }

  if(level->goal_capacity < goal_count){
    level->goals = ALLOC_ARRAY(arena, Goal, goal_count);
    level->goal_capacity = goal_count;
  }

  int goal_index = 0;
  for (int i = 0; i < cell_count; i++) {
    if(goal_cells[i] == 0) continue;
    int x;
    int y;
    Convert1DTo2D(i, level->w, &x, &y);
    level->goals[goal_index] = {x, y, GetLocalTileID(goal_cells[i], result)};
    goal_index++;
  }
  level->goalCount = goal_count;
}

  level->overlay_cells = nullptr;
  vector<uint16_t> overlay = AssetManagement::GetCellDataFromJsonLayer(result, "ground_overlay", &found);
  if(found){
    level->overlay_cells = ALLOC_ARRAY(arena, uint16_t, cell_count);
    for (int i = 0; i < cell_count; i++) {
      level->overlay_cells[i] = overlay[i] == 0 ? 0 : GetLocalTileID(overlay[i], result) + 1;
    }
  }
  level->overlay_cells_2 = nullptr;
  vector<uint16_t> overlay_2 = AssetManagement::GetCellDataFromJsonLayer(result, "ground_overlay_2", &found);
  if(found){
    level->overlay_cells_2 = ALLOC_ARRAY(arena, uint16_t, cell_count);
    for (int i = 0; i < cell_count; i++) {
      level->overlay_cells_2[i] = overlay_2[i] == 0 ? 0 : GetLocalTileID(overlay_2[i], result) + 1;
    }
  }
  level->overlay_cells_3 = nullptr;
  vector<uint16_t> overlay_3 = AssetManagement::GetCellDataFromJsonLayer(result, "ground_overlay_3", &found);
  if(found){
    level->overlay_cells_3 = ALLOC_ARRAY(arena, uint16_t, cell_count);
    for (int i = 0; i < cell_count; i++) {
      level->overlay_cells_3[i] = overlay_3[i] == 0 ? 0 : GetLocalTileID(overlay_3[i], result) + 1;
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
  entity->x_next = x;
  entity->y_next = y;
  entity->id = entity_id;
  entity->action = Actions::NONE;
  entity->shake_duration = 0;
  entity->shake_cooldown = 0;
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
    if(!level->tileset->walkableBuffer[level->objects_cells[i] - 1]) return false;
  }
  return true;
}

bool IsSolid(int x, int y, LevelData* level){
  if(x < 0 || y < 0 || x >= level->w || y >= level->h) return true;
  int i = y * level->w + x;
  
  if(level->tileset->solidBuffer[level->cells[i]]) return true;

  if(level->objects_cells != nullptr && level->objects_cells[i] != 0){
    if(level->tileset->solidBuffer[level->objects_cells[i] - 1]) return true;
  }
  return false;
}

bool IsSlippery(int x, int y, LevelData* level){
  if(x < 0 || y < 0 || x >= level->w || y >= level->h) return true;
  int i = y * level->w + x;
  
  if(level->tileset->slipperyBuffer[level->cells[i]]) return true;

  if(level->objects_cells != nullptr && level->objects_cells[i] != 0){
    if(level->tileset->slipperyBuffer[level->objects_cells[i] - 1]) return true;
  }
  return false;
 }

bool IsLava(int x, int y, LevelData* level) {
  if(x < 0 || y < 0 || x >= level->w || y >= level->h) return false;
  int i = y * level->w + x;

  if (level->tileset->lavaBuffer[level->cells[i]]) return true;

  if (level->overlay_cells != nullptr && level->overlay_cells[i] != 0) {
    if (level->tileset->lavaBuffer[level->overlay_cells[i] - 1]) return true;
  }
  return false;
}

// TODO: Make sure nothing here is missing in the new implementation and then remove this.
void LavaCreatureFinishMelting(Entity* entity, LevelData* level, CommandBuffer* command_buffer) {
  if (!IsLava(entity->x, entity->y, level)) return;
  uint16_t oldTile = GetCellID(level, entity->x, entity->y);
  printf("Lava Creature Over Lava\n");
  TileChangeCommand tile(entity->x, entity->y, oldTile, 31); // int is ID of the tile
  Push(command_buffer, tile, level);
}

// TODO: Make sure nothing here is missing in the new implementation and then remove this.
void LavaCreatureOverLava(LevelData* level, CommandBuffer* command_buffer) {

  for (int i = 0; i < level->entityCount; i++) {
    Entity* entity = &level->entityBuffer[i];
    if (!entity->active) continue;

      if (entity->id == ENTITY_ID::LAVACREATURE || entity->id == ENTITY_ID::SLIME) {
      if (!IsActing(entity) && IsLava(entity->x, entity->y, level)) {
        if (entity->id == ENTITY_ID::SLIME) PlaySFX(SFX_ID::SIZZLE_SLIME_MELTING, 0.75f);
        if (entity->id == ENTITY_ID::LAVACREATURE) PlaySFX(SFX_ID::LAVA_CREATURE_IN_LAVA, 0.8f);
        SetActionCommand dissolve(entity, Actions::FALLING);
        command_buffer->timestamp--;
        Push(command_buffer, dissolve, level);
        command_buffer->timestamp++;
      }
    }
  }
}
bool HasTile(uint16_t tileID, LevelData* level) {
  int cellCount = level->w * level->h;

  for (int i = 0; i < cellCount; i++) {
    if (level->cells[i] == tileID)
    {
      return true;
    }
  }
  return false;
}

uint16_t GetCellID(LevelData* level, int x, int y){
  return level->cells[y * level->w + x];
}

Entity* GetEntity(LevelData* level, int x, int y, int* entityIndex){
  for (int i = 0; i < level->entityCount; i++) {
    Entity& entity = level->entityBuffer[i];
    if (!entity.active) continue;
    if(entity.x == x && entity.y == y){
      if (entityIndex != nullptr) *entityIndex = i;
      return &level->entityBuffer[i];
    }
  }
  
  return nullptr; 
}

Entity* GetEntity(Entity** entities, int length, int x, int y, int* entityIndex){
  for (int i = 0; i < length; i++) {
    if(entities[i]->x == x && entities[i]->y == y){
      if (entityIndex != nullptr) *entityIndex = i;
      return entities[i];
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
