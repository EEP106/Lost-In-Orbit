#include "levelSelectMenu.h"
#include "SDL3/SDL_render.h"
#include "SDL3/SDL_scancode.h"
#include "common.h"
#include "fontLibrary.h"
#include "gameState.h"
#include "rendering.h"
#include <algorithm>
#include <cstring>

static constexpr int COLS = 3;
static constexpr int MAX_LEVELS = 128;

static int g_sel = 0;
static SDL_FRect g_rects[MAX_LEVELS];
static SDL_FRect g_button = {};

static bool Inside(const SDL_FRect& r, float x, float y){
  return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

static float TextWidth(FontAtlas* font, const char* text){
  float w = 0;
  for(const char* c = text; *c != STOP_CHAR; c++) w += font->glyphs[*c].atlasPosition.w;
  return w;
}

static void Label(const char* path, char* out, int size){
  const char* name = strrchr(path, '/');
  name = name ? name + 1 : path;
  int n = 0;
  while(name[n] && name[n] != '.' && n < size - 1){ out[n] = name[n]; n++; }
  out[n] = '\0';
}

static void Tint(FontAtlas* font, bool highlighted){
  SDL_SetTextureColorMod(font->atlasTexture, 255, highlighted ? 220 : 255, highlighted ? 0 : 255);
}

int UpdateLevelSelect(Input* input, int count){
  count = std::min(count, MAX_LEVELS);
  if(KeyPressed(input, SDL_SCANCODE_ESCAPE)) return LEVELSELECT_BACK;

  int rows = (count + COLS - 1) / COLS;
  if(KeyPressed(input, SDL_SCANCODE_UP))    g_sel = (g_sel - 1 + count) % count;
  if(KeyPressed(input, SDL_SCANCODE_DOWN))  g_sel = (g_sel + 1) % count;
  if(KeyPressed(input, SDL_SCANCODE_LEFT))  g_sel = std::max(g_sel - rows, 0);
  if(KeyPressed(input, SDL_SCANCODE_RIGHT)) g_sel = std::min(g_sel + rows, count - 1);

  for(int i = 0; i < count; i++){
    if(!Inside(g_rects[i], input->mouse_x, input->mouse_y)) continue;
    if(input->mouse_magnitude > 0.1f) g_sel = i;
    if(MousePressed(input, MouseButtons::LEFT)) return i;
  }
  if(KeyPressed(input, SDL_SCANCODE_RETURN)) return g_sel;
  return -1;
}

void DrawLevelSelect(GameData* data, SDL_Renderer* renderer, const char* const* paths, int count){
  count = std::min(count, MAX_LEVELS);
  int w, h;
  SDL_GetCurrentRenderOutputSize(renderer, &w, &h);
  FontAtlas* font = &data->font_Game;
  const float glyph_h = font->glyphs['H'].atlasPosition.h;

  Sprite* menu_background = GetSprite(SPRITE_ID::Map_Background, data->spriteBuffer);
  float menuScale = std::max((float)w / menu_background->width, (float)h / menu_background->height) / UPSCALE_FACTOR;
  RenderSprite_World(menu_background, renderer, nullptr, w / 2.0f, h / 2.0f, menuScale);

  RenderText(font, "Select level (ESC to go back)", renderer, nullptr, w / 2.0f, h, Alignment::Centered);

  int rows = (count + COLS - 1) / COLS;
  float line_h = (h * 0.80f) / rows;
  float textScale = std::min(1.0f, line_h / (glyph_h * 1.1f));
  float col_w = (w * 0.90f) / COLS;

  for(int i = 0; i < count; i++){
    char label[32];
    Label(paths[i], label, sizeof(label));
    float x = w * 0.05f + (i / rows) * col_w;
    float y = h * 0.14f + (i % rows) * line_h;
    g_rects[i] = {x, y, TextWidth(font, label) * textScale, glyph_h * textScale};

    Tint(font, i == g_sel);
    RenderText(font, label, renderer, nullptr, x, y, Alignment::Left, textScale);
  }
  Tint(font, false);
}