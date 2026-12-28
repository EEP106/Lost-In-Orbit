#pragma once
#include "input.h"
struct GameData;
struct SDL_Renderer;

enum class LevelGroup { Normal, Lava, Ice, LavaIce, Hidden };

struct LevelInfo {
  const char* path;
  const char* text;
  int upscale;
  LevelGroup group;
};

constexpr int LEVELSELECT_BACK = -2;
bool IsBonusLevel(const LevelInfo& level);

void ResetLevelSelect();
int  UpdateLevelSelect(Input* input, const LevelInfo* levels, int count, const bool* completed);
void DrawLevelSelect(GameData* data, SDL_Renderer* renderer, const LevelInfo* levels, int count);