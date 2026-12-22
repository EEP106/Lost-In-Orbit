#include "levelSelectMenu.h"
#include "SDL3/SDL_render.h"
#include "SDL3/SDL_scancode.h"
#include "common.h"
#include "fontLibrary.h"
#include "gameState.h"
#include "rendering.h"
#include <algorithm>
#include <cstdio>

static constexpr int COLS = 3;
static constexpr int MAX_LEVELS = 128;
static constexpr int GROUP_COUNT = (int)LevelGroup::Hidden;

enum class View { Planets, List };

// must match LevelGroup enum in levelselectmenu.h
static const SPRITE_ID PLANET_SPRITES[GROUP_COUNT] = {
  SPRITE_ID::Planet_Slime, SPRITE_ID::Planet_Lava, SPRITE_ID::Planet_Ice, SPRITE_ID::Planet_Ice_And_Lava,
};
static const char* GROUP_NAMES[GROUP_COUNT] = {"Normal", "Lava", "Ice", "Lava + Ice"};

static View mapView = View::Planets;
static int selectedPlanet = 0;
static int selectedLevel = 0;
static int previousSelectedPlanet = 0;
static int previousSelectedLevel = 0;
static bool somethingPressed = false;
static SDL_FRect levelTextRect[MAX_LEVELS];
static SDL_FRect planetRect[GROUP_COUNT];

static bool Inside(const SDL_FRect& r, float x, float y){
  return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

static float TextWidth(FontAtlas* font, const char* text){
  float w = 0;
  for(const char* c = text; *c != STOP_CHAR; c++) w += font->glyphs[*c].atlasPosition.w;
  return w;
}

static int Collect(const LevelInfo* levels, int count, int group, int* out){
  int n = 0;
  for(int i = 0; i < count && n < MAX_LEVELS; i++){
    if((int)levels[i].group == group) out[n++] = i;
  }
  return n;
}

static bool IsUnlocked(const LevelInfo* levels, const bool* completed, int global_index){
  for(int i = global_index - 1; i >= 0; i--){
    if(levels[i].group == levels[global_index].group) return completed[i];
  }
  return true;
}

static void OpenGroup(int group){
  selectedPlanet = group;
  selectedLevel = 0;
  mapView = View::List;
  std::fill(std::begin(levelTextRect), std::end(levelTextRect), SDL_FRect{});
}

void ResetLevelSelect(){
  mapView = View::Planets;
  std::fill(std::begin(levelTextRect), std::end(levelTextRect), SDL_FRect{});
  std::fill(std::begin(planetRect), std::end(planetRect), SDL_FRect{});
}
static void IsSomethingPressed() {
  if (somethingPressed) {
    PlaySFX(SFX_ID::UI_BUTTON_PRESSED);
    somethingPressed = false;
  }
}
int UpdateLevelSelect(Input* input, const LevelInfo* levels, int count, const bool* completed){
  if(mapView == View::Planets){
     if(KeyPressed(input, SDL_SCANCODE_ESCAPE)) return LEVELSELECT_BACK;

    if(KeyPressed(input, SDL_SCANCODE_LEFT))  selectedPlanet = (selectedPlanet - 1 + GROUP_COUNT) % GROUP_COUNT;
    if(KeyPressed(input, SDL_SCANCODE_RIGHT)) selectedPlanet = (selectedPlanet + 1) % GROUP_COUNT;

    if(KeyPressed(input, SDL_SCANCODE_M))g_audioSystem->isMuted = muteSong(g_audioSystem->isMuted);

    for(int i = 0; i < GROUP_COUNT; i++){
      if(!Inside(planetRect[i], input->mouse_x, input->mouse_y)) continue;
      if(input->mouse_magnitude > 0.1f) selectedPlanet = i;
      if(MousePressed(input, MouseButtons::LEFT)) {
        OpenGroup(i);
        somethingPressed = true;
        IsSomethingPressed();
        return -1;
      }
    }
    if(KeyPressed(input, SDL_SCANCODE_RETURN)) {
      OpenGroup(selectedPlanet);
      somethingPressed = true;
    }
    if (previousSelectedPlanet != selectedPlanet) {
      PlaySFX(SFX_ID::UI_BUTTON_SELECT);
      previousSelectedPlanet = selectedPlanet;
    }
    IsSomethingPressed();
    return -1;
  }

  if(KeyPressed(input, SDL_SCANCODE_ESCAPE)){ mapView = View::Planets; return -1; }

  int idx[MAX_LEVELS];
  int n = Collect(levels, count, selectedPlanet, idx);
  if(n == 0) return -1;
  selectedLevel = std::min(selectedLevel, n - 1);

  int rows = (n + COLS - 1) / COLS;
  auto moveSelection = [&](int step, bool wrap){
    int target = selectedLevel;
    for(int tries = 0; tries < n; tries++){
      target += step;
      if(wrap) target = (target + n) % n;
      else if(target < 0 || target >= n) return;
      if(IsUnlocked(levels, completed, idx[target])){ selectedLevel = target; return; }
    }
  };

  if(KeyPressed(input, SDL_SCANCODE_UP))    moveSelection(-1, true);
  if(KeyPressed(input, SDL_SCANCODE_DOWN))  moveSelection(1, true);
  if(KeyPressed(input, SDL_SCANCODE_LEFT))  moveSelection(-rows, false);
  if(KeyPressed(input, SDL_SCANCODE_RIGHT)) moveSelection(rows, false);

  for(int i = 0; i < n; i++){
    if(!Inside(levelTextRect[i], input->mouse_x, input->mouse_y)) continue;
    if(input->mouse_magnitude > 0.1f && IsUnlocked(levels, completed, idx[i])) selectedLevel = i;
    if(MousePressed(input, MouseButtons::LEFT) && IsUnlocked(levels, completed, idx[i])) {
      somethingPressed = true;
      IsSomethingPressed();
      return idx[i];
    }
  }
  if(KeyPressed(input, SDL_SCANCODE_RETURN) && IsUnlocked(levels, completed, idx[selectedLevel])) {
    somethingPressed = true;
    IsSomethingPressed();
    return idx[selectedLevel];
  }

  if (previousSelectedLevel != selectedLevel) {
    PlaySFX(SFX_ID::UI_BUTTON_SELECT);
    previousSelectedLevel = selectedLevel;
  }

  return -1;
}

struct PlanetLayout { float x, y, size; };
static const PlanetLayout PLANET_LAYOUT[GROUP_COUNT] = {
  //x % of screen width, y percent of screen height, size percent of sceen height
  {0.15f, 0.5f, 0.5f},   // Normal
  {0.5, 0.3, 0.6f},   // Lava
  {0.5, 0.74, 0.5f},   // Ice
  {0.85f, 0.5f, 0.4f},   // Lava + Ice
};

static constexpr SDL_Color PLANET_NORMAL_TINT   = {200, 200, 200, 255};
static constexpr SDL_Color PLANET_SELECTED_TINT = {255, 255, 255, 255};

static void DrawPlanets(GameData* data, SDL_Renderer* renderer, int w, int h){
  FontAtlas* font = &data->font_Game;
  RenderText(font, "Select a planet (ESC to go back)", renderer, nullptr, w / 2.0f, h * 0.04f, Alignment::Centered);

  for(int i = 0; i < GROUP_COUNT; i++){
    const PlanetLayout& p = PLANET_LAYOUT[i];
    bool selected = (i == selectedPlanet);

    float cx = w * p.x;
    float cy = h * p.y;
    float diameter = h * p.size;
    //scale size of planet when selected
    float d = diameter * (selected ? 1.05f : 1.0f);

    Sprite* planet = GetSprite(PLANET_SPRITES[i], data->spriteBuffer);
    float cell_w = (float)planet->width / std::max(1, planet->sprite_count_x);

    SDL_Color c = selected ? PLANET_SELECTED_TINT : PLANET_NORMAL_TINT;
    SDL_SetTextureColorMod(planet->texture, c.r, c.g, c.b);
    RenderSprite_World(planet, renderer, nullptr, cx, cy, d / (cell_w * UPSCALE_FACTOR));
    SDL_SetTextureColorMod(planet->texture, 255, 255, 255);

    planetRect[i] = {cx - diameter / 2.0f, cy - diameter / 2.0f, diameter, diameter};
  }
}

// same order as LevelGroup / PLANET_SPRITES
static const SPRITE_ID LEVEL_SPRITES[GROUP_COUNT] = {
  SPRITE_ID::Level_Slime, SPRITE_ID::Level_Lava, SPRITE_ID::Level_Ice, SPRITE_ID::Level_Ice_And_Lava,
};

static void DrawList(GameData* data, SDL_Renderer* renderer, const LevelInfo* levels, int count, int w, int h){
  FontAtlas* font = &data->font_Game;
  const float glyph_h = font->glyphs['H'].atlasPosition.h;

  int idx[MAX_LEVELS];
  int n = Collect(levels, count, selectedPlanet, idx);

  char title[64];
  snprintf(title, sizeof(title), "%s levels (ESC to go back)", GROUP_NAMES[selectedPlanet]);
  RenderText(font, title, renderer, nullptr, w / 2.0f, h * 0.04f, Alignment::Centered);

  if(n == 0){
    RenderText(font, "No levels", renderer, nullptr, w / 2.0f, h * 0.45f, Alignment::Centered);
    return;
  }

  Sprite* sprite = GetSprite(LEVEL_SPRITES[selectedPlanet], data->spriteBuffer);
  float sprite_w = (float)sprite->width / std::max(1, sprite->sprite_count_x);

  static const SPRITE_ID COMPLETED_MARK_SPRITE = SPRITE_ID::Level_Completed;
  static const SPRITE_ID LOCKED_MARK_SPRITE = SPRITE_ID::Level_Locked;
  const bool* completed = data->scenes.gameplay.levelCompleted;
  Sprite* completedMark = GetSprite(COMPLETED_MARK_SPRITE, data->spriteBuffer);
  Sprite* lockedMark = GetSprite(LOCKED_MARK_SPRITE, data->spriteBuffer);
  float mark_w = (float)completedMark->width / std::max(1, completedMark->sprite_count_x);

  int rows = (n + COLS - 1) / COLS;
  float cell_w = (w * 0.90f) / COLS;
  float cell_h = (h * 0.80f) / rows;
  float levelPLanetSize = std::min(cell_w, cell_h) * 0.9f;
  float textScale = levelPLanetSize * 0.4f / glyph_h;

  for(int i = 0; i < n; i++){
    float cx = w * 0.05f + (i / rows) * cell_w + cell_w / 2.0f;
    float cy = h * 0.14f + (i % rows) * cell_h + cell_h / 2.0f;
    bool selected = (i == selectedLevel);

    int global = idx[i];
    bool unlocked = IsUnlocked(levels, completed, global);

    SDL_Color c = selected ? PLANET_SELECTED_TINT : PLANET_NORMAL_TINT;
    if(!unlocked) c = {110, 110, 110, 255};   // color of locked levels
    SDL_SetTextureColorMod(sprite->texture, c.r, c.g, c.b);
    RenderSprite_World(sprite, renderer, nullptr, cx, cy, levelPLanetSize / (sprite_w * UPSCALE_FACTOR));
    SDL_SetTextureColorMod(sprite->texture, 255, 255, 255);

    char label[16];
    snprintf(label, sizeof(label), "%d", i + 1);
    RenderText(font, label, renderer, nullptr, cx, cy - (glyph_h - 10) * textScale / 2.0f, Alignment::Centered, textScale); // int is height ofset

    levelTextRect[i] = {cx - levelPLanetSize / 2.0f, cy - levelPLanetSize / 2.0f, levelPLanetSize, levelPLanetSize};

    if(completed[global]){
      float mark_size = levelPLanetSize * 0.35f;
      float mx = cx + levelPLanetSize * 0.4f; // x pos reletive to level planet
      float my = cy - levelPLanetSize * 0.4f;
      RenderSprite_World(completedMark, renderer, nullptr, mx, my, mark_size / (mark_w * UPSCALE_FACTOR));
    }
    if (!unlocked)
    {
      float mark_size = levelPLanetSize * 0.35f;
      float mx = cx + levelPLanetSize * 0.4f;
      float my = cy - levelPLanetSize * 0.4f;
      RenderSprite_World(lockedMark, renderer, nullptr, mx, my, mark_size / (mark_w * UPSCALE_FACTOR));
    }

  }
}

void DrawLevelSelect(GameData* data, SDL_Renderer* renderer, const LevelInfo* levels, int count){
  int w, h;
  SDL_GetCurrentRenderOutputSize(renderer, &w, &h);

  Sprite* menu_background = GetSprite(SPRITE_ID::Map_Background, data->spriteBuffer);
  float menuScale = std::max((float)w / menu_background->width, (float)h / menu_background->height) / UPSCALE_FACTOR;
  RenderSprite_World(menu_background, renderer, nullptr, w / 2.0f, h / 2.0f, menuScale);

  if(mapView == View::Planets) DrawPlanets(data, renderer, w, h);
  else DrawList(data, renderer, levels, count, w, h);
}