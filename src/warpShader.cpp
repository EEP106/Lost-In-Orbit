#include "warpShader.h"
#include "SDL3/SDL_gpu.h"
#include "SDL3/SDL_iostream.h"
#include "SDL3/SDL_log.h"
#include "SDL3/SDL_properties.h"

namespace {
  const char* PROP_SHADER = "lio.shader.warp";
  const char* PROP_STATE  = "lio.shader.warp.state";
  const char* PROP_FAILED = "lio.shader.warp.failed";
  const char* WARP_SPIRV_PATH = "assets/shaders/portal_warp.frag.spv";

  struct WarpUniforms { float progress, center_x, center_y, aspect, size_scale, pad1, pad2, pad3; };

  SDL_GPURenderState* GetWarpState(SDL_Renderer* renderer){
    SDL_PropertiesID props = SDL_GetGlobalProperties();
    if(SDL_GetBooleanProperty(props, PROP_FAILED, false)) return nullptr;
    SDL_GPURenderState* state = (SDL_GPURenderState*)SDL_GetPointerProperty(props, PROP_STATE, nullptr);
    if(state) return state;

    SDL_GPUDevice* device = SDL_GetGPURendererDevice(renderer);
    if(!device || !(SDL_GetGPUShaderFormats(device) & SDL_GPU_SHADERFORMAT_SPIRV)){
      SDL_SetBooleanProperty(props, PROP_FAILED, true);
      return nullptr;
    }
    size_t size = 0;
    void* code = SDL_LoadFile(WARP_SPIRV_PATH, &size);
    if(!code){
      SDL_Log("warp shader: could not load %s: %s", WARP_SPIRV_PATH, SDL_GetError());
      SDL_SetBooleanProperty(props, PROP_FAILED, true);
      return nullptr;
    }
    SDL_GPUShaderCreateInfo info = {};
    info.code = (const Uint8*)code;
    info.code_size = size;
    info.entrypoint = "main";
    info.format = SDL_GPU_SHADERFORMAT_SPIRV;
    info.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    info.num_samplers = 1;
    info.num_uniform_buffers = 1;
    SDL_GPUShader* shader = SDL_CreateGPUShader(device, &info);
    SDL_free(code);
    if(!shader){
      SDL_Log("warp shader: SDL_CreateGPUShader failed: %s", SDL_GetError());
      SDL_SetBooleanProperty(props, PROP_FAILED, true);
      return nullptr;
    }
    SDL_GPURenderStateCreateInfo ci = {};
    ci.fragment_shader = shader;
    state = SDL_CreateGPURenderState(renderer, &ci);
    if(!state){
      SDL_Log("warp shader: SDL_CreateGPURenderState failed: %s", SDL_GetError());
      SDL_ReleaseGPUShader(device, shader);
      SDL_SetBooleanProperty(props, PROP_FAILED, true);
      return nullptr;
    }
    SDL_SetPointerProperty(props, PROP_SHADER, shader);
    SDL_SetPointerProperty(props, PROP_STATE, state);
    return state;
  }
}

namespace SHADERS {
  bool BeginWarp(SDL_Renderer* renderer, const WarpParams& p){
    SDL_GPURenderState* state = GetWarpState(renderer);
    if(!state) return false;
    WarpUniforms u = {};
    u.progress = p.progress; u.center_x = p.center_x; u.center_y = p.center_y; u.aspect = p.aspect;
    u.size_scale = p.size_scale;
    SDL_SetGPURenderStateFragmentUniforms(state, 0, &u, sizeof(u));
    SDL_SetGPURenderState(renderer, state);
    return true;
  }
  void EndWarp(SDL_Renderer* renderer){ SDL_SetGPURenderState(renderer, nullptr); }

  void KillWarp(SDL_Renderer* renderer){
    SDL_PropertiesID props = SDL_GetGlobalProperties();
    SDL_SetGPURenderState(renderer, nullptr);
    SDL_GPURenderState* state = (SDL_GPURenderState*)SDL_GetPointerProperty(props, PROP_STATE, nullptr);
    if(state) SDL_DestroyGPURenderState(state);
    SDL_GPUShader* shader = (SDL_GPUShader*)SDL_GetPointerProperty(props, PROP_SHADER, nullptr);
    SDL_GPUDevice* device = SDL_GetGPURendererDevice(renderer);
    if(shader && device) SDL_ReleaseGPUShader(device, shader);
    SDL_ClearProperty(props, PROP_STATE);
    SDL_ClearProperty(props, PROP_SHADER);
    SDL_ClearProperty(props, PROP_FAILED);
  }
}