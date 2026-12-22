#include "mainmenu.h"
#include "SDL3/SDL_scancode.h"
#include "arena.h"
#include "button.h"
#include "common.h"
#include "fontLibrary.h"
#include "gameState.h"
#include "input.h"
#include "rendering.h"
#include "spriteLibrary.h"
#include "rippleShaders.h"
#include <cassert>
#include <algorithm>

static float g_screen_w = SCREEN_WIDTH;
static float g_screen_h = SCREEN_HEIGHT;
static bool Muted = false;

void MainMenu::SetScreenSize(float w, float h){
  g_screen_w = w;
  g_screen_h = h;
}
 
static void LayoutButtons(MainMenu* mainmenu){
  static const float offsets_y[] = {50.0f, 170.0f, 290.0f};;   // vertical offset from screen center, per button
  for (int i = 0; i < mainmenu->button_count && i < (int)(sizeof(offsets_y) / sizeof(float)); i++) {
    Button* button = &mainmenu->buttons[i];
    button->rect.x = g_screen_w / 5.0f - button->rect.w / 2.0f;
    button->rect.y = g_screen_h / 2.0f + offsets_y[i] - button->rect.h / 2.0f;
  }
}

void InitializeMenu(MainMenu* mainmenu, Sprite* spriteBuffer, FontAtlas* font, Memory::Arena* arena_main){
  assert(mainmenu->initialized == false);
  mainmenu->button_count = 3;
  mainmenu->buttons = ALLOC_ARRAY(arena_main, Button, mainmenu->button_count);
  
  SetupButton(&mainmenu->buttons[0], ButtonType::START_GAME, spriteBuffer, {SCREEN_WIDTH / 2.0, SCREEN_HEIGHT / 2.0 , 300, 110}, Alignment::Centered, nullptr, nullptr); 
  SetupButton(&mainmenu->buttons[1], ButtonType::RESET_PROGRESS, spriteBuffer, {SCREEN_WIDTH / 2.0, (SCREEN_HEIGHT / 2.0), 300, 110}, Alignment::Centered, nullptr, nullptr);
  SetupButton(&mainmenu->buttons[2], ButtonType::QUIT, spriteBuffer, {SCREEN_WIDTH / 2.0, (SCREEN_HEIGHT / 2.0), 300, 110}, Alignment::Centered, nullptr, nullptr);  


  mainmenu->background_horizon = GetSprite(SPRITE_ID::Menu_Horizon, spriteBuffer);
  mainmenu->background_asteroid_back = GetSprite(SPRITE_ID::Menu_Asteroid_Back, spriteBuffer);
  mainmenu->background_asteroid_front = GetSprite(SPRITE_ID::Menu_Asteroid_Front, spriteBuffer);
  mainmenu->background_middle = GetSprite(SPRITE_ID::Menu_Middle, spriteBuffer);
  mainmenu->background_front = GetSprite(SPRITE_ID::Menu_Front, spriteBuffer);

  mainmenu->activeButtonIndex = 0;
  mainmenu->previousButtonIndex = 0;
  mainmenu->initialized = true;
}

void UpdateMenu(GameData* data){
  MainMenu* mainmenu = &data->scenes.mainMenu;
  LayoutButtons(mainmenu);
  Input* input = &data->input;
  mainmenu->activeButtonCount = GetActiveButtonCount(mainmenu->buttons, mainmenu->button_count);
  if(mainmenu->activeButtonCount == 0){
    return;
  }
  mainmenu->activeButtons = ALLOC_ARRAY(data->arena_scratch, Button*, mainmenu->activeButtonCount);
  
  int index = 0;
  for (int i = 0; i < mainmenu->button_count; i++) {
    Button* button = &mainmenu->buttons[i];
    if(button->is_active){
      mainmenu->activeButtons[index] = button;
      index += 1;
    }
  }

  int* buttonIndex = &mainmenu->activeButtonIndex;
  int* previousButtonIndex = &mainmenu->activeButtonIndex;

  bool anyHoveredOver = false;
  bool mouseMoving = input->mouse_magnitude > 0.1;
  if(mouseMoving){
     for (int i = 0; i < mainmenu->activeButtonCount; i++) {
      Button* button = mainmenu->activeButtons[i];
      if(IsHoveredOver(button, input->mouse_x, input->mouse_y)){
        anyHoveredOver = true;
        *buttonIndex = i;
        break;
      }
    } 
  }

  bool up = KeyPressed(input, SDL_SCANCODE_UP);
  bool down = KeyPressed(input, SDL_SCANCODE_DOWN);

  if(up || down){
    int direction = up ? -1 : 1;
    *buttonIndex += direction + mainmenu->activeButtonCount;
    *buttonIndex = *buttonIndex % mainmenu->activeButtonCount;
  }
    
  Button* selected = mainmenu->activeButtons[*buttonIndex];

  if(selected != nullptr){
    if(KeyPressed(input, SDL_SCANCODE_RETURN)){
        PressButton(mainmenu->activeButtons[*buttonIndex], data);
        return;
    }

    if(IsHoveredOver(selected, input->mouse_x, input->mouse_y)){
      if(MousePressed(input, MouseButtons::LEFT)){
        PressButton(selected, data);
        return;
      }
    } 
  }
  // Checks if the active button has changed. And if it does, then play the SELECT sound.
  if (mainmenu->activeButtonIndex != mainmenu->previousButtonIndex) {
    PlaySFX(SFX_ID::UI_BUTTON_SELECT, 0.5);
    mainmenu->previousButtonIndex = mainmenu->activeButtonIndex;
  }

  if (KeyPressed(input, SDL_SCANCODE_M)) {
    g_audioSystem->isMuted = muteSong(g_audioSystem->isMuted);
  }
}

void DrawMenu(MainMenu* mainmenu, SDL_Renderer* renderer, Sprite* spriteBuffer, Input* input, const uint64_t* ticks_total){
  LayoutButtons(mainmenu);
  float ticks = (float)(*ticks_total) / FPS;

  Sprite* horizon = mainmenu->background_horizon;
  float scale = std::max(g_screen_w / horizon->width, g_screen_h / horizon->height) / UPSCALE_FACTOR;
  scale *= 1.2f;
  float mouse_x = input->mouse_x;
  float mouse_y = input->mouse_y;
  float center_x = g_screen_w / 2.0f;
  float center_y = g_screen_h / 2.0f;
  float offset_x = center_x - mouse_x;
  float offset_y = center_y - mouse_y;
  
  SHADERS::BeginRipple(renderer, 5, {ticks, 0.004f, 3.0f, 0.4f, 0.0f});
  RenderSprite_World(GetSprite(SPRITE_ID::Menu_Horizon, spriteBuffer), renderer, NULL, center_x, center_y, scale);
  SHADERS::EndRipple(renderer);

  RenderSprite_World(GetSprite(SPRITE_ID::Game_Logo, spriteBuffer), renderer, NULL, g_screen_w/5, 230, (scale* 0.6));
  RenderSprite_World(GetSprite(SPRITE_ID::Menu_Asteroid_Back, spriteBuffer),  renderer, NULL, center_x*1.3 + (offset_x / 10), center_y*1.1 + (offset_y / 10), scale* 0.8);
  RenderSprite_World(GetSprite(SPRITE_ID::Menu_Asteroid_Front, spriteBuffer), renderer, NULL, center_x*1.0 + (offset_x / 25), center_y*1.1 + (offset_y / 25), scale* 0.8);
  RenderSprite_World(GetSprite(SPRITE_ID::Menu_Middle, spriteBuffer),      renderer, NULL, center_x*1.1 + (offset_x / 20), center_y*1.1 + (offset_y / 20), scale* 0.8);
  RenderSprite_World(GetSprite(SPRITE_ID::Menu_Front, spriteBuffer),       renderer, NULL, center_x*1.1 + (offset_x / 25), center_y*1.1 + (offset_y / 25), scale* 0.8);
  for (int i = 0; i < mainmenu->activeButtonCount; i++) {
    Button* button = mainmenu->activeButtons[i];
    if(button->is_dynamic){
      RenderButton_Dynamic(button, i == mainmenu->activeButtonIndex, renderer);
    }
    else{
      RenderButton(button, i == mainmenu->activeButtonIndex, renderer);
    }
  }

  mainmenu->activeButtonCount = 0;
}
