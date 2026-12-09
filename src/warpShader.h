#pragma once
#include "SDL3/SDL_render.h"

namespace SHADERS {
  struct WarpParams { float progress; float center_x; float center_y; float aspect; };
  bool BeginWarp(SDL_Renderer* renderer, const WarpParams& params); // false if the shader is unavailable
  void EndWarp(SDL_Renderer* renderer);
  void KillWarp(SDL_Renderer* renderer);
}