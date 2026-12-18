#pragma once

#include "SDL3/SDL_render.h"
#include "gameState.h"
#include "input.h"

extern "C" {
   __declspec(dllexport) void Initialize(GameData* data, SDL_Window* window, SDL_Renderer* renderer);
   __declspec(dllexport) bool HandleEvents(GameData* data, SDL_Event event);
   __declspec(dllexport) void Draw(GameData* data, SDL_Renderer* renderer);
   __declspec(dllexport) void Update(GameData* data, float dt);
   __declspec(dllexport) void OnQuit(SDL_Renderer* renderer);
   void ChangeScene(GameData* data, SCENE_TYPES new_scene, bool animate = true);
   void StartLevel(Gameplay* gameplay, Memory::Arena* arena_commands, Memory::Arena* arena_entities, Input* input);
}
inline bool completed_tutorial;
inline bool seen_intro;
void ResetProgress(Gameplay* gameplay);
void CompleteAllLevels(Gameplay* gameplay);
int GetTutorialStartLevel(const Gameplay* gameplay);