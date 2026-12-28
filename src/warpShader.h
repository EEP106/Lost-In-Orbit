#pragma once
#include "SDL3/SDL_render.h"

namespace SHADERS {
  struct WarpParams { float progress; float center_x; float center_y; float aspect; float size_scale = 1.0f; };

  constexpr float WARP_REFERENCE_UPSCALE = 5.0f;
  constexpr float WARP_SIZE_PER_UPSCALE  = 1.0f / 3.0f;

  inline float WarpSizeScale(int upscale, float reference = WARP_REFERENCE_UPSCALE, float per_step  = WARP_SIZE_PER_UPSCALE){
    float s = 1.0f + ((float)upscale - reference) * per_step;
    return s < 0.1f ? 0.1f : s;
  }

  bool BeginWarp(SDL_Renderer* renderer, const WarpParams& params);
  void EndWarp(SDL_Renderer* renderer);
  void KillWarp(SDL_Renderer* renderer);
}