
#include "spriteLibrary.h"
#include "SDL3_Image/SDL_image.h"
#include "common.h"
#include "entity.h"
#include <cassert>
#include <cmath>

using namespace std;


const char* FALLBACK_PATH = "assets/sprites/fallback.png";

// X axis is negative ofset, so if you want to move the sprite to the left make the first number after the sprite folder path higher

static const SpriteDataEntry all_sprite_data[] = {
  {SPRITE_ID::Fallback, FALLBACK_PATH,8,8},
  //  SLIME
  {SPRITE_ID::Slime, "assets/sprites/Slime.png",256,256,2,1,2},
  {SPRITE_ID::Slime_Right, "assets/sprites/Slime_Right.png",768, 256, 6, 1, 8, NOT_SET, NOT_SET, 512},
  {SPRITE_ID::Slime_Left, "assets/sprites/Slime_Left.png",768, 256, 6, 1, 8, NOT_SET, NOT_SET, 512},
  {SPRITE_ID::Slime_Up, "assets/sprites/Slime_Up.png",256, 768, 6, 1, 8, NOT_SET, NOT_SET, 512},
  {SPRITE_ID::Slime_Down, "assets/sprites/Slime_Down.png",256, 768, 6, 1, 8, NOT_SET, NOT_SET, 512},
  {SPRITE_ID::Slime_Melt, "assets/sprites/Slime_Melt.png",256, 256, 5, 1, 8, NOT_SET, NOT_SET, 512},

  {SPRITE_ID::Dropshadow, "assets/sprites/dropshadow.png", 256, 128},
  {SPRITE_ID::black_1x1, "assets/sprites/1x1_black.png",0,0},
  {SPRITE_ID::titlescreen_background, "assets/sprites/titlescreen.png"},
  {SPRITE_ID::Space_Test_Background, "assets/sprites/Space_Test_Background.png"},
  {SPRITE_ID::selection_marker, "assets/sprites/selection_marker.png",9,9},
  {.id = SPRITE_ID::dungeon_tileset, .path = "assets/sprites/Lost_In_Orbit_Tileset.png", .pivot_x = 0, .pivot_y = 0, .cell_width = 512, .cell_height = 512},
  {SPRITE_ID::Goal, "assets/sprites/Goal.png"},
  {SPRITE_ID::Goal_Portal, "assets/sprites/Portal.png", 256, 340, 5, 1, 4}, // last int is framerate
  {SPRITE_ID::Goal_Portal_Flipped, "assets/sprites/Portal_Flipped.png", 256, 340, 5, 1, 4}, 

  //  MENU
  {SPRITE_ID::Menu_Horizon, "assets/sprites/mainmenu_background.png"},
  {SPRITE_ID::Menu_Asteroid_Back, "assets/sprites/Menu_Asteroid_Back.png"},
  {SPRITE_ID::Menu_Asteroid_Front, "assets/sprites/Menu_Asteroid_Front.png"},
  {SPRITE_ID::Menu_Middle, "assets/sprites/mainmenu_middle.png"},
  {SPRITE_ID::Menu_Front, "assets/sprites/mainmenu_front.png"},

  // MAP
  {SPRITE_ID::Map_Background, "assets/sprites/Map_Background.png"},
  {SPRITE_ID::Planet_Slime, "assets/sprites/Planet_Slime.png"},
  {SPRITE_ID::Planet_Ice, "assets/sprites/Planet_Ice.png"},
  {SPRITE_ID::Planet_Lava, "assets/sprites/Planet_Lava.png"},
  {SPRITE_ID::Planet_Ice_And_Lava, "assets/sprites/Planet_Ice_And_Lava.png"},
  {SPRITE_ID::Level_Slime, "assets/sprites/Level_Slime.png"},
  {SPRITE_ID::Level_Ice, "assets/sprites/Level_Ice.png"},
  {SPRITE_ID::Level_Lava, "assets/sprites/Level_Lava.png"},
  {SPRITE_ID::Level_Ice_And_Lava, "assets/sprites/Level_Ice_And_Lava.png"},
  {SPRITE_ID::Level_Completed, "assets/sprites/Level_Completed.png"},
  {SPRITE_ID::Level_Locked, "assets/sprites/Level_Locked.png"},

  {SPRITE_ID::Button_Basic, "assets/sprites/basic_button.png",0,0,3,3},
  {SPRITE_ID::Button_Fancy, "assets/sprites/button_fancy.png", 0, 0, 1, 2},
  {SPRITE_ID::Button_Start, "assets/sprites/button_Start.png", 0, 0, 1, 2},
  {SPRITE_ID::Button_Resume, "assets/sprites/Button_Resume.png", 0, 0, 1, 2},
  {SPRITE_ID::Button_Main_Menu, "assets/sprites/Button_Main_Menu.png", 0, 0, 1, 2},
  {SPRITE_ID::Button_Map, "assets/sprites/Button_Map.png", 0, 0, 1, 2},
  {SPRITE_ID::Button_Quit, "assets/sprites/Button_Quit.png", 0, 0, 1, 2},
  {SPRITE_ID::Button_Reset_Progress, "assets/sprites/Button_Reset_Progress.png", 0, 0, 1, 2},
  {SPRITE_ID::Game_Logo, "assets/sprites/Game_Logo.png"},
  {SPRITE_ID::Speed_Up, "assets/sprites/Speed_Up.png"},

  //  CHARACTER
  {SPRITE_ID::Alien_Sprite, "assets/sprites/Test_Entity.png",256,956},
  {SPRITE_ID::Alien_Idle_Right, "assets/sprites/Alien_Idle_Right.png",256,592,2,1,2},
  {SPRITE_ID::Alien_Idle_Left, "assets/sprites/Alien_Idle_Left.png",256,592,2,1,2},
  {SPRITE_ID::Alien_Idle_Up, "assets/sprites/Alien_Idle_Up.png",256,592,2,1,2},
  {SPRITE_ID::Alien_Idle_Down, "assets/sprites/Alien_Idle_Down.png",256,592,2,1,2},
  {SPRITE_ID::Alien_Walk_Right, "assets/sprites/Alien_Walk_Right.png", 768, 592, 6, 1, 8, NOT_SET, NOT_SET, 512},
  {SPRITE_ID::Alien_Walk_Left, "assets/sprites/Alien_Walk_Left.png", 768, 592, 6, 1, 8, NOT_SET, NOT_SET, 512},
  {SPRITE_ID::Alien_Walk_Up, "assets/sprites/Alien_Walk_Up.png", 256, 768, 6, 1, 8, NOT_SET, NOT_SET, 512},
  {SPRITE_ID::Alien_Walk_Down, "assets/sprites/Alien_Walk_Down.png", 256, 768, 6, 1, 8, NOT_SET, NOT_SET, 512},
  {SPRITE_ID::Alien_Float_Down, "assets/sprites/Alien_Float_Down.png", 256, 900, 4, 1, 2},
  {SPRITE_ID::Alien_Falling, "assets/sprites/Alien_Falling.png", 256, 956},

  {SPRITE_ID::test_entity, "assets/sprites/fallback.png"},
  {SPRITE_ID::Background_Asteroid_1, "assets/sprites/Background_Asteroid_1.png"},
  {SPRITE_ID::Background_Asteroid_2, "assets/sprites/Background_Asteroid_2.png"},

  //  LAVA CREATURE
  {SPRITE_ID::Lava_Creature_Idle, "assets/sprites/Lava_Creature_Idle.png",256,256,4,1,2},
  {SPRITE_ID::Lava_Creature_Pushing, "assets/sprites/Lava_Creature_Pushing.png",256,256},
  {SPRITE_ID::Lava_Creature_Down, "assets/sprites/Lava_Creature_Down.png",256,256,6,1,8},
  {SPRITE_ID::Lava_Creature_Melting, "assets/sprites/Lava_Creature_Melting.png",256,256,7,1,8},
};

static SpriteRenderInfo WalkFrame(Entity* entity, Sprite* sprite, float cycles = 1.0f){
  int count = GetSpriteCount(sprite);
  int frame = (int)(entity->progress_01 * cycles * count) % count;
  return {frame, sprite};
}

static SpriteRenderInfo IdleFrame(Sprite* sprite, const uint64_t* ticks_total){
  int count = GetSpriteCount(sprite);
  int frame = 0;
  if(count > 1 && sprite->framerate > 0){
    frame = (int)((*ticks_total * sprite->framerate) / FPS % count);
  }
  return {frame, sprite};
}

static SPRITE_ID SlimeMoveSprite(int dir){
  switch(dir){
    case 1:  return SPRITE_ID::Slime_Right;
    case 2:  return SPRITE_ID::Slime_Left;
    case 3:  return SPRITE_ID::Slime_Up;
    default: return SPRITE_ID::Slime_Down;
  }
}
/*static SPRITE_ID CreatureMoveSprite(int dir){
  switch(dir){
    case 1:  return SPRITE_ID::Lava_Creature_Idle;
    case 2:  return SPRITE_ID::Lava_Creature_Idle;
    case 3:  return SPRITE_ID::Lava_Creature_Idle;
    default: return SPRITE_ID::Lava_Creature_Down;
  }
}*/

static SPRITE_ID AlienMoveSprite(int dir){
  switch(dir){
    case 1:  return SPRITE_ID::Alien_Walk_Right;
    case 2:  return SPRITE_ID::Alien_Walk_Left;
    case 3:  return SPRITE_ID::Alien_Walk_Up;
    default: return SPRITE_ID::Alien_Walk_Down;
  }
}

static SPRITE_ID AlienIdleSprite(Direction facing){
  switch(facing){
    case Direction::RIGHT: return SPRITE_ID::Alien_Idle_Right;
    case Direction::LEFT: return SPRITE_ID::Alien_Idle_Left;
    case Direction::DOWN: return SPRITE_ID::Alien_Idle_Up;
    case Direction::UP:
    default: return SPRITE_ID::Alien_Idle_Down;
  }
}

SpriteRenderInfo GetSprite_FromEntityState(Entity* entity, Sprite* spritebuffer, const uint64_t* ticks_total, bool floating){  
  switch (entity->id) {
    case ENTITY_ID::PLAYER:{
      
      //if(floating){
        //prite* float_sprite = GetSprite(SPRITE_ID::Alien_Float_Down, spritebuffer);
        //return IdleFrame(float_sprite, ticks_total);
     //}
      if (entity->action == Actions::FALLING){
        //return GetSprite(SPRITE_ID::Alien_Falling, spritebuffer);
        return IdleFrame(GetSprite(AlienIdleSprite(entity->facing_current), spritebuffer), ticks_total);
      }
      
      bool moving = entity->action == Actions::MOVING;
      int dir = 0;
      if(moving){
        if(entity->x_next > entity->x)      dir = 1;
        else if(entity->x_next < entity->x) dir = 2;
        else if(entity->y_next < entity->y) dir = 3;
        else if(entity->y_next > entity->y) dir = 4;
        entity->entity_last_move = *ticks_total;
      }
      
      if(dir != 0 && (entity->entity_anim_state == 0 || dir != entity->entity_anim_dir)){
        entity->entity_anim_state = 1;
        entity->entity_anim_dir = dir;
        entity->entity_anim_start = *ticks_total;
      }
      
      if(entity->entity_anim_state == 1){
        Sprite* s = GetSprite(AlienMoveSprite(entity->entity_anim_dir), spritebuffer);
        uint64_t duration = (uint64_t)(GetSpriteCount(s) * FPS / s->framerate);
        uint64_t elapsed = *ticks_total - entity->entity_anim_start;
        if(elapsed < duration){
          return {(int)(elapsed * s->framerate / FPS), s};
        }
        entity->entity_anim_state = 2;
      }
      
      if(entity->entity_anim_state == 2 && !moving && *ticks_total - entity->entity_last_move > FPS / 4){
        entity->entity_anim_state = 0;
      }
      return IdleFrame(GetSprite(AlienIdleSprite(entity->facing_current), spritebuffer), ticks_total);

    } 
    case ENTITY_ID::LAVACREATURE:{
    if(entity->action == Actions::MOVING){
        entity->entity_last_move = *ticks_total;
      }
      bool pushed = entity->action == Actions::MOVING || (entity->entity_last_move != 0 && *ticks_total - entity->entity_last_move < FPS / 10);

      if(pushed){
        return {0, GetSprite(SPRITE_ID::Lava_Creature_Pushing, spritebuffer)};   // single frame
      }
      return IdleFrame(GetSprite(SPRITE_ID::Lava_Creature_Idle, spritebuffer), ticks_total);
    }
    case ENTITY_ID::TEST_ENTITY:{
    return GetSprite(SPRITE_ID::test_entity, spritebuffer);
    }
    case ENTITY_ID::SLIME:{
      bool moving = entity->action == Actions::MOVING;
      int dir = 0;
      if(moving){
        if(entity->x_next > entity->x)      dir = 1;
        else if(entity->x_next < entity->x) dir = 2;
        else if(entity->y_next < entity->y) dir = 3;
        else if(entity->y_next > entity->y) dir = 4;
        entity->entity_last_move = *ticks_total;
      }
      
      if(dir != 0 && (entity->entity_anim_state == 0 || dir != entity->entity_anim_dir)){
        entity->entity_anim_state = 1;
        entity->entity_anim_dir = dir;
        entity->entity_anim_start = *ticks_total;
      }
      
      if(entity->entity_anim_state == 1){
        Sprite* s = GetSprite(SlimeMoveSprite(entity->entity_anim_dir), spritebuffer);
        uint64_t duration = (uint64_t)(GetSpriteCount(s) * FPS / s->framerate);
        uint64_t elapsed = *ticks_total - entity->entity_anim_start;
        if(elapsed < duration){
          return {(int)(elapsed * s->framerate / FPS), s};
        }
        entity->entity_anim_state = 2;
      }
      
      if(entity->entity_anim_state == 2 && !moving && *ticks_total - entity->entity_last_move > FPS / 4){
        entity->entity_anim_state = 0;
      }
      return IdleFrame(GetSprite(SPRITE_ID::Slime, spritebuffer), ticks_total);
    }
    default:
    return GetSprite(SPRITE_ID::Fallback, spritebuffer);
  }  
}

Sprite* GetSprite(SPRITE_ID sprite_id, Sprite* spriteBuffer){
  Sprite* sprite = &spriteBuffer[(int)sprite_id];
  if(sprite == nullptr || sprite->texture == nullptr){
    assert(sprite_id != SPRITE_ID::Fallback);
    return GetSprite(SPRITE_ID::Fallback, spriteBuffer);
  }
  return &spriteBuffer[(int)sprite_id];
}

Sprite* GetSpriteFromID(ENTITY_ID id, Sprite* spriteBuffer){
  Sprite* sprite_to_return = nullptr;
  
  switch (id) {
    case ENTITY_ID::LAVACREATURE:
    sprite_to_return = &spriteBuffer[(int)SPRITE_ID::Lava_Creature_Idle];
    break;
    case ENTITY_ID::TEST_ENTITY:
    sprite_to_return = &spriteBuffer[(int)SPRITE_ID::test_entity];
    break;
    case ENTITY_ID::PLAYER:
    sprite_to_return = &spriteBuffer[(int)SPRITE_ID::Alien_Falling];
    break;
    case ENTITY_ID::SLIME:
    sprite_to_return = &spriteBuffer[(int)SPRITE_ID::Slime];
    break;
  }
  
  if(sprite_to_return == nullptr || sprite_to_return->texture == nullptr){
    sprite_to_return = &spriteBuffer[(int)SPRITE_ID::Fallback];
  }
  
  return sprite_to_return;
}



namespace AssetManagement{
  void LoadAllSprites(Sprite* spriteBuffer, SDL_Renderer *renderer){
    for (SpriteDataEntry entry : all_sprite_data) {
      LoadSprite(spriteBuffer, entry, renderer);
    }
  }
  
  void LoadSprite(Sprite* spriteBuffer, SpriteDataEntry entry, SDL_Renderer* renderer){
    SDL_Surface* surface = IMG_Load(entry.path); 
    if(surface == nullptr){
      surface = IMG_Load(FALLBACK_PATH);
    }
    assert(surface != nullptr);
    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
    Sprite* sprite = &spriteBuffer[(int)entry.id];
    sprite->texture = texture;
    sprite->height = texture->h;
    sprite->width = texture->w;
    if(entry.pivot_x == NOT_SET || entry.pivot_y == NOT_SET){
      sprite->pivot_x = sprite->width / 2;
      sprite->pivot_y = sprite->height / 2;
    }
    else{
      sprite->pivot_x = entry.pivot_x;
      sprite->pivot_y = entry.pivot_y;
    }
    
    if(entry.cell_width != NOT_SET && entry.cell_height != NOT_SET){
      sprite->sprite_count_x = sprite->width  / entry.cell_width;
      sprite->sprite_count_y = sprite->height / entry.cell_height;
    }
    else{
      sprite->sprite_count_x = entry.tileset_cell_count_x;
      sprite->sprite_count_y = entry.tileset_cell_count_y;
    }
    sprite->framerate = entry.framerate;
    float cell_w = sprite->sprite_count_x > 0 ? (float)sprite->width / sprite->sprite_count_x : (float)sprite->width;
    sprite->pixels_per_tile = entry.pixels_per_tile > 0 ? entry.pixels_per_tile : cell_w;
    
    SDL_DestroySurface(surface);
  }
}
