#pragma once
#include "input.h"
struct GameData;
struct SDL_Renderer;

constexpr int LEVELSELECT_BACK = -2;

int  UpdateLevelSelect(Input* input, int count);
void DrawLevelSelect(GameData* data, SDL_Renderer* renderer, const char* const* paths, int count);