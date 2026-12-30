#include "levelSelectMenu.h"
#include "SDL3/SDL_render.h"
#include "SDL3/SDL_scancode.h"
#include "common.h"
#include "fontLibrary.h"
#include "gameState.h"
#include "rendering.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

static constexpr int COLS = 3;
static constexpr int MAX_LEVELS = 128;
static constexpr int GROUP_COUNT = (int)LevelGroup::Hidden;
static constexpr float BONUS_SIZE_SCALE = 0.7f;
static constexpr float BONUS_OFFSET = 0.95f;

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

bool IsBonusLevel(const LevelInfo& level){
  static const char suffix[] = "_bonus.tmj";
  size_t len = strlen(level.path);
  size_t s = sizeof(suffix) - 1;
  return len >= s && strcmp(level.path + len - s, suffix) == 0;
}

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
  const bool bonus = IsBonusLevel(levels[global_index]);
  for(int i = global_index - 1; i >= 0; i--){
    if(levels[i].group != levels[global_index].group) continue;
    if(!bonus && IsBonusLevel(levels[i])) continue;  // normal levels ignore bonus levels
    return completed[i];
  }
  return true;
}

static int BuildSlots(const LevelInfo* levels, const int* idx, int n, int* slot, int* first){
  int normals = 0;
  for(int i = 0; i < n; i++){
    if(IsBonusLevel(levels[idx[i]]) && normals > 0){
      slot[i] = normals - 1;
    }
    else{
      slot[i] = normals;
      first[normals++] = i;
    }
  }
  return normals;
}

static bool IsAttachedBonus(const int* slot, int i){
  return i > 0 && slot[i] == slot[i - 1];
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

  int slot[MAX_LEVELS], first[MAX_LEVELS];
  int normals = BuildSlots(levels, idx, n, slot, first);
  int rows = (normals + COLS - 1) / COLS;

  // move between normal levels (bonus levels are reached with LEFT/RIGHT)
  auto moveSlot = [&](int step, bool wrap){
    int s = slot[selectedLevel];
    for(int tries = 0; tries < normals; tries++){
      s += step;
      if(wrap) s = (s + normals) % normals;
      else if(s < 0 || s >= normals) return;
      if(IsUnlocked(levels, completed, idx[first[s]])){ selectedLevel = first[s]; return; }
    }
  };

  if(KeyPressed(input, SDL_SCANCODE_UP))   moveSlot(-1, true);
  if(KeyPressed(input, SDL_SCANCODE_DOWN)) moveSlot(1, true);

  if(KeyPressed(input, SDL_SCANCODE_LEFT)){
    if(IsAttachedBonus(slot, selectedLevel)) selectedLevel--;
    else moveSlot(-rows, false);
  }
  if(KeyPressed(input, SDL_SCANCODE_RIGHT)){
    int next = selectedLevel + 1;
    if(!IsAttachedBonus(slot, selectedLevel) && next < n && IsAttachedBonus(slot, next)
       && IsUnlocked(levels, completed, idx[next])){
      selectedLevel = next;
    }
    else moveSlot(rows, false);
  }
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
  {0.15f, 0.5f, 0.4f},   // Normal
  {0.5, 0.3, 0.4f},   // Lava
  {0.5, 0.74, 0.4f},   // Ice
  {0.85f, 0.5f, 0.4f},   // Lava + Ice
};

static constexpr SDL_Color PLANET_NORMAL_TINT   = {200, 200, 200, 255};
static constexpr SDL_Color PLANET_SELECTED_TINT = {255, 255, 255, 255};
static constexpr float COMPLETEDLEVELTEXT_OFFSET_X = 0.40f;  // completed level tracker text + star offset
static constexpr float COMPLETEDLEVELTEXT_OFFSET_Y = 0.55f;
static constexpr float COMPLETEDLEVELTEXT_TEXT_HEIGHT = 0.045f; // text height/size as a % of screen height

static void CountGroup(const LevelInfo* levels, int count, const bool* completed, int group, int* done, int* total){
  *done = 0;
  *total = 0;
  for(int i = 0; i < count; i++){
    if((int)levels[i].group != group) continue;
    (*total)++;
    if(completed[i]) (*done)++;
  }
}

static void DrawPlanets(GameData* data, SDL_Renderer* renderer, const LevelInfo* levels, int level_count, int w, int h){
  FontAtlas* font = &data->font_Game;
  RenderText(font, "Select a planet (ESC to go back)", renderer, nullptr, w / 2.0f, h * 0.04f, Alignment::Centered);

  const bool* completed = data->scenes.gameplay.levelCompleted;
  Sprite* star = GetSprite(SPRITE_ID::Level_Completed, data->spriteBuffer);
  const float star_cell_w = (float)star->width / std::max(1, star->sprite_count_x);
  const float glyph_h = font->glyphs['H'].atlasPosition.h;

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

    int done, total;
    CountGroup(levels, level_count, completed, i, &done, &total);
    if(total > 0){
      char text[32];
      snprintf(text, sizeof(text), "%d/%d", done, total);

      float text_scale = (h * COMPLETEDLEVELTEXT_TEXT_HEIGHT) / glyph_h;
      float text_w = TextWidth(font, text) * text_scale;
      float text_h = glyph_h * text_scale;
      float star_size = text_h * 1.3f;
      float gap = text_h * 0.15f;

      float total_w = text_w + gap + star_size;
      float ax = cx + diameter * COMPLETEDLEVELTEXT_OFFSET_X;
      float ay = cy + diameter * COMPLETEDLEVELTEXT_OFFSET_Y;
      float left = ax - total_w / 2.0f;

      RenderText(font, text, renderer, nullptr, left, ay - text_h / 2.0f, Alignment::Left, text_scale);
      RenderSprite_World(star, renderer, nullptr, left + text_w + gap + star_size / 2.0f, ay, star_size / (star_cell_w * UPSCALE_FACTOR));
    }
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
  
  int number = 0;
  int slot[MAX_LEVELS], first[MAX_LEVELS];
  int normals = BuildSlots(levels, idx, n, slot, first);
  int rows = (normals + COLS - 1) / COLS;
  float cell_w = (w * 0.90f) / COLS;
  float cell_h = (h * 0.80f) / rows;
  float levelPLanetSize = std::min(cell_w, cell_h) * 0.9f;

  for(int i = 0; i < n; i++){
    bool bonus = IsAttachedBonus(slot, i);
    float size = bonus ? levelPLanetSize * BONUS_SIZE_SCALE : levelPLanetSize;
    float textScale = size * 0.4f / glyph_h;

    float cx = w * 0.05f + (slot[i] / rows) * cell_w + cell_w / 2.0f;
    float cy = h * 0.14f + (slot[i] % rows) * cell_h + cell_h / 2.0f;
    if(bonus) cx += levelPLanetSize * BONUS_OFFSET;   // parent keeps its exact position
    bool selected = (i == selectedLevel);

    int global = idx[i];
    bool unlocked = IsUnlocked(levels, completed, global);

    SDL_Color c = selected ? PLANET_SELECTED_TINT : PLANET_NORMAL_TINT;
    if(!unlocked) c = {110, 110, 110, 255};
    SDL_SetTextureColorMod(sprite->texture, c.r, c.g, c.b);
    RenderSprite_World(sprite, renderer, nullptr, cx, cy, size / (sprite_w * UPSCALE_FACTOR));
    SDL_SetTextureColorMod(sprite->texture, 255, 255, 255);

    char label[16];
    if(bonus) snprintf(label, sizeof(label), "%dB", slot[i] + 1);
    else      snprintf(label, sizeof(label), "%d", slot[i] + 1);
    RenderText(font, label, renderer, nullptr, cx, cy - (glyph_h - 10) * textScale / 2.0f, Alignment::Centered, textScale);

    levelTextRect[i] = {cx - size / 2.0f, cy - size / 2.0f, size, size};

    if(completed[global] || !unlocked){
      float mark_size = size * 0.35f;
      float mx = cx + size * 0.4f;
      float my = cy + size * 0.35f;
      Sprite* mark = !unlocked ? lockedMark : completedMark;
      RenderSprite_World(mark, renderer, nullptr, mx, my, mark_size / (mark_w * UPSCALE_FACTOR));
    }
  }
}

void DrawLevelSelect(GameData* data, SDL_Renderer* renderer, const LevelInfo* levels, int count){
  int w, h;
  SDL_GetCurrentRenderOutputSize(renderer, &w, &h);

  Sprite* menu_background = GetSprite(SPRITE_ID::Map_Background, data->spriteBuffer);
  float menuScale = std::max((float)w / menu_background->width, (float)h / menu_background->height) / UPSCALE_FACTOR;
  RenderSprite_World(menu_background, renderer, nullptr, w / 2.0f, h / 2.0f, menuScale);

  if(mapView == View::Planets) DrawPlanets(data, renderer, levels, count, w, h);
  else DrawList(data, renderer, levels, count, w, h);
}