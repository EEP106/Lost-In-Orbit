#pragma once

#include "input.h"
struct GameData;
struct SDL_Renderer;
struct Button;
struct Sprite;
struct FontAtlas;
namespace Memory{
  struct Arena;
}

struct MainMenu {
  void SetScreenSize(float w, float h);
  Button* buttons;
  int button_count;
  int activeButtonIndex;
  int previousButtonIndex;
  Button** activeButtons;
  int activeButtonCount;
  bool initialized;
  Sprite* background_horizon;
  Sprite* background_asteroid_back;
  Sprite* background_asteroid_front;
  Sprite* background_middle;
  Sprite* background_front;
};

void InitializeMenu(MainMenu* mainmenu, Sprite* spriteBuffer, FontAtlas* font, Memory::Arena* arena_main);
void UpdateMenu(GameData* data);
void DrawMenu(MainMenu* mainmenu, SDL_Renderer* renderer, Sprite* spriteBuffer, Input* input, const uint64_t* ticks_total);
