#pragma once
#include "arena.h"
#include "audioSystem.h"
#include "camera.h"
#include "command.h"
#include "entity.h"
#include "fontLibrary.h"
#include "game_logic.h"
#include "imgui/imgui_internal.h"
#include "input.h"
#include "leveleditor.h"
#include "levels.h"
#include "mainmenu.h"
#include "spriteLibrary.h"
#include <cstdint>
#include <cstring>


enum class SCENE_TYPES { NONE, TITLESCREEN, MAINMENU, GAME, CREDITS, LEVELSELECT };
static constexpr int MAX_SAVED_LEVELS = 128;

struct Action{
  Memory::Arena* arena_action;
  ActionBuffer* actionBuffer;
  int currentStep = 0;

  void Clear(){
    actionBuffer = nullptr;
    Reset(arena_action);
    currentStep = 0;
  }

  void StoreActionBuffer(ActionBuffer buffer){
    if (actionBuffer != nullptr){
      assert(currentStep >= actionBuffer->lastStep);
    }

    currentStep = 0;
    Reset(arena_action);

    actionBuffer = ALLOC(arena_action, ActionBuffer);
    *actionBuffer = buffer;
    actionBuffer->commands = ALLOC_ARRAY(arena_action, AnyCommand, actionBuffer->index);
    actionBuffer->commandSteps = ALLOC_ARRAY(arena_action, int, actionBuffer->index);

    memcpy(actionBuffer->commands, buffer.commands, actionBuffer->index * sizeof(AnyCommand));
    memcpy(actionBuffer->commandSteps, buffer.commandSteps, actionBuffer->index * sizeof(int));
  }

  void Step(CommandBuffer* commandBuffer, LevelData* level){    
    int stepLength = 0;
    AnyCommand *stepActions = actionBuffer->GetStep(currentStep, stepLength);

    for (int i = 0; i < stepLength; i++) {
      AnyCommand& command = stepActions[i];
      command.command.timestamp = commandBuffer->timestamp;
      Queue(commandBuffer, command);
    }

    if (stepLength > 0){
      Flush(commandBuffer, level);
    }

    currentStep++;
  }
};

struct Gameplay {
  CommandBuffer* commandBuffer;
  Action currentAction;
  LevelData* levels;
  int levelCount;
  int currentLevelIndex;
  int loadedLevelCount;
  float undo_timer;
  bool initialized;
  bool paused;
  int pause_index;
  int previous_pause_button_index;
  int pending_level = -1;
  bool levelCompleted[MAX_SAVED_LEVELS];

  bool lavaCreatureIntoLava;
  float lavaCreatureIntoLavaSoundTimer;
  float lavaCreatureIntoLavaNextSound;
};

struct Transition {
  enum States {
    Inactive,
    FadeTo,
    FadeFrom
  };
  bool level_warp = false;
  States state;
  float fade_time_elapsed;
  float fade_time_duration = 1;
};

struct TitleScreen {
  Sprite* background;
};

struct Credits {
  float scrollspeed; 
};

struct Scenes{
  Gameplay gameplay;
  MainMenu mainMenu;
  TitleScreen titlescreen;
  Credits credts;
};

struct EditorData{
  bool showDevPanel; 
  float* fps_buffer;
  int fps_buffer_count;

  bool edit_level;
  Editor editor;
  int fps_buffer_index;
};


struct GameData {
  SCENE_TYPES scene_current;
  SCENE_TYPES scene_previous;
  Scenes scenes;
  Transition transition;
  EditorData editor_data;
  Input input;
  Sprite* spriteBuffer;
  Tileset* tilesetBuffer;
  AudioSystem audio;
  uint64_t* ticks_total;
  FontAtlas font;
  FontAtlas font_Game;
  FontAtlas font_Old;
  
  bool running;
  Memory::Arena* arena_main;
  Memory::Arena* arena_levels;
  Memory::Arena* arena_entities;
  Memory::Arena* arena_images;
  Memory::Arena* arena_commands;
  Memory::Arena* arena_input;
  Memory::Arena* arena_scratch;
  Camera camera;
  ImGuiContext* imGui_context;
  const float* dt;  
  float* dt_scaler;
  
 };

inline LevelData* GetCurrentLevel(Gameplay* game){
    return &game->levels[game->currentLevelIndex];
}
