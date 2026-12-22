#pragma once
#include <cstdint>
#include "Parsers/json.hpp"
#include "tilesetLibrary.h"
#include "entity.h"
#include "arena.h"
#include "command.h"
using namespace Memory;

struct Goal{
  int x;
  int y;
  int tile_id;
};

struct LevelData{
  int w;
  int h;
  uint16_t* cells;
  uint16_t* original_cells;
  Goal* goals;
  int goalCount; 
  const char* level_path;
  Entity* entityBuffer;
  int entityCount;
  const Tileset* tileset;
  uint16_t* objects_cells;
  uint16_t* overlay_cells;
  uint16_t* overlay_cells_2;
  uint16_t* overlay_cells_3;
  int cell_capacity;
  int goal_capacity;
  };

int GetGoalFrameCount(int tile_id);
bool IsWalkable(int x, int y, LevelData* level);
bool IsSolid(int x, int y, LevelData* level);
bool IsSlippery(int x, int y, LevelData* level);
bool IsLava(int x, int y, LevelData* level);
void LavaCreatureOverLava(LevelData* level, CommandBuffer* command_Buffer);
void LavaCreatureFinishMelting(Entity* entity, LevelData* level, CommandBuffer* command_buffer);
void CreateLevel(Arena* arena, LevelData* level, Tileset* tileset, const char* level_name);
void resetCells(LevelData* level);
void CreateEntities(LevelData* lvl_data, Arena* arena);
Entity* GetNextAvailableEntity(Entity* entityBuffer, int bufferSize);
void AddEntity(ENTITY_ID entity_id, int x, int y, LevelData* level);
void RemoveEntity(int x, int y, LevelData* level);
bool HasTile(uint16_t tileID, LevelData* level);
uint16_t GetCellID(LevelData* level ,int x, int y);
Entity* GetEntity(LevelData* level, int x, int y, int* entityIndex = nullptr);
Entity* GetEntity(Entity** entities, int length, int x, int y, int* entityIndex = nullptr);
Entity* RaycastFirstEntity(int x_origin, int y_origin, Direction direction, LevelData* level, bool ignore_walls = false);

namespace AssetManagement{
  std::vector<uint16_t> GetCellDataFromJsonLayer(nlohmann::json& parsedJson, const char* layerName, bool* wasFound);
  int GetFirstNonZeroCell(std::vector<uint16_t>* list);
}
