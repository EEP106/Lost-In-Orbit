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

struct Circle { float x, y, r; };

static View mapView = View::Planets;
static int selectedPlanet = 0;
static int selectedLevel = 0;
static SDL_FRect levelTextRect[MAX_LEVELS];
static Circle planetRect[GROUP_COUNT];

static bool Inside(const SDL_FRect& r, float x, float y){
  return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

static bool InsideCircle(const Circle& c, float x, float y){
  float dx = x - c.x, dy = y - c.y;
  return dx * dx + dy * dy < c.r * c.r;
}

static float TextWidth(FontAtlas* font, const char* text){
  float w = 0;
  for(const char* c = text; *c != STOP_CHAR; c++) w += font->glyphs[*c].atlasPosition.w;
  return w;
}

static void Tint(FontAtlas* font, bool highlighted){
  SDL_SetTextureColorMod(font->atlasTexture, 255, highlighted ? 220 : 255, highlighted ? 0 : 255);
}

// Fills out[] with the global level indices that belong to the group, in table order. Returns how many.
static int Collect(const LevelInfo* levels, int count, int group, int* out){
  int n = 0;
  for(int i = 0; i < count && n < MAX_LEVELS; i++){
    if((int)levels[i].group == group) out[n++] = i;
  }
  return n;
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
  std::fill(std::begin(planetRect), std::end(planetRect), Circle{});
}

int UpdateLevelSelect(Input* input, const LevelInfo* levels, int count){
  if(mapView == View::Planets){
    if(KeyPressed(input, SDL_SCANCODE_ESCAPE)) return LEVELSELECT_BACK;

    if(KeyPressed(input, SDL_SCANCODE_LEFT))  selectedPlanet = (selectedPlanet - 1 + GROUP_COUNT) % GROUP_COUNT;
    if(KeyPressed(input, SDL_SCANCODE_RIGHT)) selectedPlanet = (selectedPlanet + 1) % GROUP_COUNT;

    for(int i = 0; i < GROUP_COUNT; i++){
      if(!InsideCircle(planetRect[i], input->mouse_x, input->mouse_y)) continue;
      if(input->mouse_magnitude > 0.1f) selectedPlanet = i;
      if(MousePressed(input, MouseButtons::LEFT)){ OpenGroup(i); return -1; }
    }
    if(KeyPressed(input, SDL_SCANCODE_RETURN)) OpenGroup(selectedPlanet);
    return -1;
  }

  if(KeyPressed(input, SDL_SCANCODE_ESCAPE)){ mapView = View::Planets; return -1; }

  int idx[MAX_LEVELS];
  int n = Collect(levels, count, selectedPlanet, idx);
  if(n == 0) return -1;
  selectedLevel = std::min(selectedLevel, n - 1);

  int rows = (n + COLS - 1) / COLS;
  if(KeyPressed(input, SDL_SCANCODE_UP))    selectedLevel = (selectedLevel - 1 + n) % n;
  if(KeyPressed(input, SDL_SCANCODE_DOWN))  selectedLevel = (selectedLevel + 1) % n;
  if(KeyPressed(input, SDL_SCANCODE_LEFT))  selectedLevel = std::max(selectedLevel - rows, 0);
  if(KeyPressed(input, SDL_SCANCODE_RIGHT)) selectedLevel = std::min(selectedLevel + rows, n - 1);

  for(int i = 0; i < n; i++){
    if(!Inside(levelTextRect[i], input->mouse_x, input->mouse_y)) continue;
    if(input->mouse_magnitude > 0.1f) selectedLevel = i;
    if(MousePressed(input, MouseButtons::LEFT)) return idx[i];
  }
  if(KeyPressed(input, SDL_SCANCODE_RETURN)) return idx[selectedLevel];
  return -1;
}

struct PlanetLayout { float x, y, size; };
static const PlanetLayout PLANET_LAYOUT[GROUP_COUNT] = {
  //x % of screen width, y percent of screen height, size percent of sceen height
  {0.15f, 0.5f, 0.4f},   // Normal
  {0.5, 0.3, 0.6f},   // Lava
  {0.5, 0.7, 0.6f},   // Ice
  {0.85f, 0.5f, 0.4f},   // Lava + Ice
};

static constexpr SDL_Color PLANET_NORMAL_TINT   = {180, 180, 180, 255};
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
    float d = diameter * (selected ? 1.05f : 1.0f);

    Sprite* planet = GetSprite(PLANET_SPRITES[i], data->spriteBuffer);
    float cell_w = (float)planet->width / std::max(1, planet->sprite_count_x);

    SDL_Color c = selected ? PLANET_SELECTED_TINT : PLANET_NORMAL_TINT;
    SDL_SetTextureColorMod(planet->texture, c.r, c.g, c.b);
    RenderSprite_World(planet, renderer, nullptr, cx, cy, d / (cell_w * UPSCALE_FACTOR));
    SDL_SetTextureColorMod(planet->texture, 255, 255, 255);

    planetRect[i] = {cx, cy, diameter / 2.0f};   // click area, uses the un-enlarged size so it doesn't flicker
  }
}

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

  int rows = (n + COLS - 1) / COLS;
  float line_h = (h * 0.80f) / rows;
  float textScale = std::min(1.0f, line_h / (glyph_h * 1.1f));
  float col_w = (w * 0.90f) / COLS;

  for(int i = 0; i < n; i++){
    char label[32];
    snprintf(label, sizeof(label), "Level %d", i + 1);
    float x = w * 0.05f + (i / rows) * col_w;
    float y = h * 0.14f + (i % rows) * line_h;
    levelTextRect[i] = {x, y, TextWidth(font, label) * textScale, glyph_h * textScale};

    Tint(font, i == selectedLevel);
    RenderText(font, label, renderer, nullptr, x, y, Alignment::Left, textScale);
  }
  Tint(font, false);
}

void DrawLevelSelect(GameData* data, SDL_Renderer* renderer, const LevelInfo* levels, int count){
  int w, h;
  SDL_GetCurrentRenderOutputSize(renderer, &w, &h);

  Sprite* menu_background = GetSprite(SPRITE_ID::Map_Background, data->spriteBuffer);
  float menuScale = std::max((float)w / menu_background->width, (float)h / menu_background->height) / UPSCALE_FACTOR;
  RenderSprite_World(menu_background, renderer, nullptr, w / 2.0f, h / 2.0f, menuScale);

  if(mapView == View::Planets) DrawPlanets(data, renderer, w, h);
  else                        DrawList(data, renderer, levels, count, w, h);
}