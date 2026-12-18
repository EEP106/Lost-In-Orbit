#include "Parsers/json.hpp"
#include "tilesetLibrary.h"
#include "arena.h"
#include "common.h"
#include <cassert>
#include "fstream"

using namespace nlohmann;
using namespace std;

static const TilesetDataEntry all_tilesets_data[]{
  {TILESETS::Dungeon, "assets/tilesets/dungeon_tileset.tsj"}
};

struct AnimatedTile{
  int first_id;
  int frames;
  int framerate;
};

static const AnimatedTile LAVA_CREATURE_IN_LAVA[] = {
  {31, 4, 2}, // Tiled ID, frame count, framerate
};

int AnimatedTileFrame(int tile_id, uint64_t ticks_total){
  for(const AnimatedTile& a : LAVA_CREATURE_IN_LAVA){
    if(a.first_id == tile_id){
      return tile_id + (int)((ticks_total * a.framerate) / FPS % a.frames);
    }
  }
  return tile_id;
}

uint16_t Get_Tileset_ID_Offset_From_Tilemap(int id_limit, const json& tmj_result){
  int highest_tilemap_start_id = 0;
  for (const json& tileset : tmj_result["tilesets"]) {
    int first_id = tileset["firstgid"].get<int>();
    if(first_id <= id_limit && first_id > highest_tilemap_start_id){
      highest_tilemap_start_id = first_id;
    }
  }
  return highest_tilemap_start_id;
}

uint16_t GetLocalTileID(uint16_t id_global, const json& tmj_result){
  return id_global - Get_Tileset_ID_Offset_From_Tilemap(id_global, tmj_result);
}


namespace AssetManagement{
  void LoadAllTilesets(Tileset* tilesetBuffer, Memory::Arena* arena_images){
    for (TilesetDataEntry entry : all_tilesets_data) {
      LoadTileset(&entry, tilesetBuffer, arena_images);
    }    
  }
  
  void LoadTileset(TilesetDataEntry* entry, Tileset* tilesetBuffer, Memory::Arena* arena_images){
    assert(entry->type != TILESETS::COUNT);
    assert(entry->type != TILESETS::NONE);
    
    Tileset* tileset = &tilesetBuffer[(int)entry->type];
    tileset->type = entry->type;
    fstream stream(entry->path);
    auto jsonResult = json::parse(stream);
    int tile_count = jsonResult["tilecount"].get<int>();
    tileset->walkableBuffer = ALLOC_ARRAY(arena_images, bool, tile_count);
    tileset->slipperyBuffer = ALLOC_ARRAY(arena_images, bool, tile_count);
    tileset->solidBuffer = ALLOC_ARRAY(arena_images, bool, tile_count);
    tileset->lavaBuffer = ALLOC_ARRAY(arena_images, bool, tile_count);
    
    for (int i = 0; i < tile_count; i++) {
      tileset->walkableBuffer[i] = true;
      tileset->solidBuffer[i] = false;
      tileset->slipperyBuffer[i] = false;
      tileset->lavaBuffer[i] = false;
    }
    
    auto& tiles = jsonResult["tiles"];
    
    for(const auto& tile : tiles){
      if(!tile.contains("properties")) continue;
      int tile_id = tile["id"].get<int>();
      for(const auto& tile_property : tile["properties"]){
        if(tile_property["name"] == "walkable"){
          tileset->walkableBuffer[tile_id] = tile_property["value"].get<bool>();
        }
        if(tile_property["name"] == "solid"){
          tileset->solidBuffer[tile_id] = tile_property["value"].get<bool>();
        }
        if(tile_property["name"] == "slippery"){
          tileset->slipperyBuffer[tile_id] = tile_property["value"].get<bool>();
        }
        if (tile_property["name"] == "lava") {
          tileset->lavaBuffer[tile_id] = tile_property["value"].get<bool>();
        }
      }
    }
  }
}
