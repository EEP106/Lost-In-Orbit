#pragma once

#include "SDL3/SDL_render.h"
#include "entity.h"

enum class SPRITE_ID{
  Fallback,
  Slime,
  Slime_Right,
  Slime_Left,
  Slime_Up,
  Slime_Down,
  Slime_Melt,
  Dropshadow,
  titlescreen_background,
  Space_Test_Background,
  black_1x1,
  dungeon_tileset,
  selection_marker,
  Goal,
  Goal_Portal,
  Goal_Portal_Flipped,
  Menu_Horizon,
  Menu_Asteroid_Back,
  Menu_Asteroid_Front,
  Menu_Middle,
  Menu_Front,
  Map_Background,
  Planet_Slime, 
  Planet_Ice,
  Planet_Lava,
  Planet_Ice_And_Lava,
  Level_Slime,
  Level_Ice,
  Level_Lava,
  Level_Ice_And_Lava,
  Level_Completed,
  Level_Locked,
  Button_Basic,
  Button_Fancy,
  Button_Start,
  Button_Resume,
  Button_Main_Menu,
  Button_Map,
  Button_Quit,
  Button_Reset_Progress,
  Game_Logo,
  Speed_Up,
  Alien_Sprite,
  Alien_Walk_Right,
  Alien_Walk_Left,
  Alien_Walk_Up,
  Alien_Walk_Down,
  Alien_Idle_Right,
  Alien_Idle_Left,
  Alien_Idle_Up,
  Alien_Idle_Down,
  Alien_Float_Down,
  Alien_Falling,
  test_entity,
  Background_Asteroid_1,
  Background_Asteroid_2,
  Lava_Creature_Idle,
  Lava_Creature_Pushing,
  Lava_Creature_Down,
  Lava_Creature_Melting
};

const int NOT_SET = -1;


struct Sprite{
  SDL_Texture* texture;
  int width;
  int height;
  int pivot_x;
  int pivot_y;
  int sprite_count_x;
  int sprite_count_y;
  int framerate;
  float pixels_per_tile;
};

struct SpriteRenderInfo{
  Sprite* sprite;
  int frame;
  bool flipped_x;

  SpriteRenderInfo(){
    this->sprite = nullptr;
    this->frame = 0;
    this->flipped_x = false;
  }

  SpriteRenderInfo(int frame, Sprite* sprite){
    this->frame = frame;
    this->sprite = sprite;
    this->flipped_x = false;
  }

  SpriteRenderInfo(int frame, Sprite* sprite, bool flipped_x){
    this->frame = frame;
    this->sprite = sprite;
    this->flipped_x = flipped_x;
  }

  SpriteRenderInfo(Sprite* sprite){
    this->sprite = sprite;
    this->frame = 0;
    this->flipped_x = false;
  }  
};

inline int GetSpriteCount(Sprite* sprite){
  if(sprite->sprite_count_x == NOT_SET) return 1;
  if(sprite->sprite_count_y == NOT_SET) return 1;
  return sprite->sprite_count_x * sprite->sprite_count_y;
}

struct SpriteDataEntry{
  SPRITE_ID id;
  const char* path;
  int pivot_x = NOT_SET;
  int pivot_y = NOT_SET;
  int tileset_cell_count_x = NOT_SET;
  int tileset_cell_count_y = NOT_SET;
  int framerate = NOT_SET;
  int cell_width = NOT_SET;
  int cell_height = NOT_SET;
  float pixels_per_tile = NOT_SET;
};


Sprite* GetSpriteFromID(ENTITY_ID id, Sprite* spriteBuffer);
Sprite* GetSprite(SPRITE_ID sprite_id, Sprite* spriteBuffer);
SpriteRenderInfo GetSprite_FromEntityState(Entity* entity, Sprite* spritebuffer, const uint64_t* ticks_total, bool floating = false);

namespace AssetManagement
{
  void LoadSprite(Sprite* spriteBuffer, SpriteDataEntry entry, SDL_Renderer* renderer);
  void LoadAllSprites(Sprite* spriteBuffer, SDL_Renderer* renderer);
}
