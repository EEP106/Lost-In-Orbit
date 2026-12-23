#include "button.h"
#include "collision.h"
#include "common.h"
#include "game.h"
#include "gameState.h"
#include "rendering.h"
#include "spriteLibrary.h"
#include "videoPlayer.h"
#include <algorithm>

bool IsHoveredOver(Button* button, float x, float y){
  if(button == nullptr) return false;
  if(button->is_active == false) return false;
  assert(button->type != ButtonType::NONE);
  
  return CheckCollisionInsideBounds(button->rect, x, y);
}

void SetupButton(Button* button, ButtonType type, Sprite* spriteBuffer, SDL_FRect rect, Alignment mode, FontAtlas* font, const char* text){
  assert(type != ButtonType::NONE);
  button->type = type;
  button->rect = rect;
  button->is_active = true;

  switch(button->type){
  case ButtonType::START_GAME:
  button->sprite = GetSprite(SPRITE_ID::Button_Start, spriteBuffer);
  break;
  case ButtonType::QUIT:
    button->sprite = GetSprite(SPRITE_ID::Button_Quit, spriteBuffer);
    break;
  case ButtonType::RESUME:
    button->sprite = GetSprite(SPRITE_ID::Button_Resume, spriteBuffer);
    break;
  case ButtonType::MAIN_MENU:
    button->sprite = GetSprite(SPRITE_ID::Button_Main_Menu, spriteBuffer);
    break;
  case ButtonType::MAP:
    button->sprite = GetSprite(SPRITE_ID::Button_Map, spriteBuffer);
    break;
  case ButtonType::RESET_PROGRESS:
    button->sprite = GetSprite(SPRITE_ID::Button_Reset_Progress, spriteBuffer);
    break;
  default:
    button->sprite = GetSprite(SPRITE_ID::Fallback, spriteBuffer);
    break;
  }

  if(button->rect.h <= 0){
    float cell_w = (float)button->sprite->width  / std::max(1, button->sprite->sprite_count_x);
    float cell_h = (float)button->sprite->height / std::max(1, button->sprite->sprite_count_y);
    button->rect.h = button->rect.w * cell_h / cell_w;
  }

  if(mode == Alignment::Centered){
    button->rect.x -= button->rect.w / 2;
    button->rect.y -= button->rect.h / 2;
  }

  button->font = font;
  button->text = text;
}

void PressButton(Button *button, GameData *data){
  if(button == nullptr){
    return;
  }
  assert(button->is_active);
  if (seen_intro) {
    PlaySFX(SFX_ID::UI_BUTTON_PRESSED);
  }
  switch(button->type){
  case ButtonType::NONE:
    assert(false);
  case ButtonType::START_GAME:{
    Gameplay* gp = &data->scenes.gameplay;
    if(completed_tutorial){
      ChangeScene(data, SCENE_TYPES::LEVELSELECT);
    }
    else if(!seen_intro && VideoStart("assets/videos/Intro.mp4")){
      PlaySFX(SFX_ID::FIRST_TIME_START,0.3);
      //PlaySong(SONG_ID::NONE); // TODO: Put in audio for the video here
    // intro plays
    }
    else{
      gp->currentLevelIndex = GetTutorialStartLevel(gp);
      gp->paused = false;
      ChangeScene(data, SCENE_TYPES::GAME);
    }
  break;}
  case ButtonType::RESUME:
  case ButtonType::MAIN_MENU:
  case ButtonType::MAP:
    ChangeScene(data, SCENE_TYPES::LEVELSELECT);
  break;
  case ButtonType::RESET_PROGRESS:
    ResetProgress(&data->scenes.gameplay);
  break;
  case ButtonType::QUIT:
    data->running = false;
    break;
  }
}

int GetActiveButtonCount(Button *buttons, int count){
  if(count == 0){
    return 0;
  }
  int amount = 0;
  for (int i = 0; i < count; i++) {
    if(buttons[i].is_active){
      amount++;
    }    
  }
  return amount;
}
